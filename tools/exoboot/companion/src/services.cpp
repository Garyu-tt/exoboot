#include "companion/services.hpp"
#include "companion/package.hpp"
#include "exo_ui/catalog.h"
#include "exo_ui/setup_catalog.h"
#include <bcrypt.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace companion {
namespace {
std::wstring Stamp() {
    SYSTEMTIME t{};GetLocalTime(&t);wchar_t b[40]{};
    swprintf(b,40,L"%04u-%02u-%02u %02u:%02u:%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    return b;
}
std::wstring SlotName(Slot slot) { return slot==Slot::a?L"A":slot==Slot::b?L"B":L"—"; }
std::wstring HexWord(std::uint32_t value) {
    std::wostringstream out;out<<L"0x"<<std::hex<<std::uppercase<<value;return out.str();
}
constexpr std::size_t max_records=160,max_logs=320;
std::uint64_t Decimal64(const std::wstring& value) {
    if(value.empty()||value.size()>20)throw std::runtime_error("Invalid version number");
    std::uint64_t number=0;
    for(wchar_t c:value){if(c<L'0'||c>L'9'||number>(UINT64_MAX-static_cast<unsigned>(c-L'0'))/10u)
        throw std::runtime_error("Invalid version number");number=number*10u+static_cast<unsigned>(c-L'0');}
    return number;
}
std::pair<exui_version,std::wstring> VersionedArgument(const std::wstring& argument) {
    const auto bar=argument.find(L'|'),slash=argument.find(L'/');
    if(bar==std::wstring::npos||slash==std::wstring::npos||slash>=bar)throw std::runtime_error("An explicit displayed owner version is required");
    exui_version version{Decimal64(argument.substr(0,slash)),Decimal64(argument.substr(slash+1,bar-slash-1))};
    if(!version.epoch||!version.revision)throw std::runtime_error("Invalid displayed owner version");
    return {version,argument.substr(bar+1)};
}
std::mutex journal_mutex;
void ClearPrivilegedSnapshot(UiState& s) {
    s.active_slot.reset();s.inactive_slot.reset();s.slot_state.reset();
    s.firmware.reset();s.meapi_result.clear();
    // A palette authorized by an earlier key must never survive key changes or
    // an authentication failure. The current firmware has no theme contract.
    s.console_palette.reset();s.theme_sync_note.clear();
    s.platform_theme.reset();s.can_edit_theme=false;s.can_zephyr=false;
    s.theme_edit_owned=false;s.platform_capabilities=0;
    s.theme_write_receipt=s.parameter_write_receipt=0;
    s.parameter.reset();s.update_risk_acknowledged=false;s.can_install_update=false;
    s.theme_sync=!s.sync_console_theme?UiThemeSync::Disabled:
        s.connection==UiConnection::Connected?UiThemeSync::Unsupported:UiThemeSync::Disconnected;
}
void ClearDeviceSnapshot(UiState& s) {
    ClearPrivilegedSnapshot(s);
    s.battery_percent.reset();s.temperature_c.reset();s.storage.reset();
    s.telemetry.clear();s.temperature_history.clear();s.latency_history.clear();
    s.device_name.clear();s.can_query=false;
    s.gateway_mode=false;s.gateway_note.clear();
    s.session_epoch=0;s.console_palette.reset();
    s.theme_sync=s.sync_console_theme?UiThemeSync::Disconnected:UiThemeSync::Disabled;
}
}
AppServices::AppServices(bool offline):offline_(offline) {
    exui_registry_init(&feature_registry_);
    if(exui_register_platform(&feature_registry_)!=EXUI_OK||exui_register_setup(&feature_registry_)!=EXUI_OK)
        throw std::runtime_error("Invalid shared platform registry");
    std::wstring warning;
    settings_=platform::LoadSettings(warning);
    // A malformed saved preference must not silently turn a requested guest
    // session into an owner-key session through the settings defaults.
    if(!warning.empty())settings_.guest_mode=true;
    settings_.autostart=platform::IsAutostartEnabled();
    state_.theme=settings_.theme==platform::Theme::Dark?UiTheme::Dark:
        settings_.theme==platform::Theme::Light?UiTheme::Light:UiTheme::System;
    const auto language=settings_.language==platform::Language::System?platform::SystemLanguage():settings_.language;
    state_.language=language==platform::Language::Russian?UiLanguage::Russian:UiLanguage::English;
    state_.auto_reconnect=settings_.auto_reconnect;state_.autostart=settings_.autostart;
    state_.minimize_to_tray=settings_.minimize_to_tray;state_.ipmi_url=settings_.ipmi_url;
    state_.offline_mode=offline_;state_.sync_console_theme=settings_.sync_console_theme;
    state_.guest_mode=settings_.guest_mode;
    if(!offline_&&!settings_.guest_mode){state_.selected_device=settings_.preferred_device;selected_path_=settings_.preferred_device;}
    state_.key_imported=!offline_&&!settings_.guest_mode&&platform::HasAdminKey();
    localize_dependencies();
    load_history();
    if(!warning.empty())record(UiSeverity::Warning,text(L"Settings",L"Настройки"),warning);
    record(UiSeverity::Info,text(L"Companion started",L"Companion запущен"),
        offline_?text(L"Offline UI validation: native USB discovery and connections are disabled.",L"Автономная проверка интерфейса: USB-поиск и подключения отключены."):
        text(L"USB discovery is read-only. Select a device to connect.",L"USB-поиск только читает устройства. Выберите консоль для подключения."));
    if(!offline_)dispatch(UiAction::RefreshDevices,L"");
    worker_=std::thread([this]{run();});
}
AppServices::~AppServices() {
    {std::lock_guard lock(mutex_);stopping_=true;queue_.clear();}
    ready_.notify_all();device_.cancel();
    if(worker_.joinable())worker_.join();
    webview_.close();
}
UiState AppServices::snapshot() const {std::lock_guard lock(mutex_);return state_;}
std::wstring AppServices::text(const wchar_t* en,const wchar_t* ru) const {
    std::lock_guard lock(mutex_);return state_.language==UiLanguage::Russian?ru:en;
}
void AppServices::publish(const std::function<void(UiState&)>& f) {
    {std::lock_guard lock(mutex_);f(state_);++state_.revision;}
    if(const auto target=notification_window_.load())PostMessageW(target,UiStateChangedMessage,0,0);
}
void AppServices::load_history() {
    try {
        auto file=std::filesystem::path(platform::DataDirectory())/L"operations.log";
        if(!std::filesystem::exists(file)||std::filesystem::file_size(file)>1024U*1024U)return;
        std::ifstream input(file,std::ios::binary);std::string line;
        while(std::getline(input,line)) {
            if(line.size()>8192)continue;
            auto clean=platform::RedactDiagnosticText(platform::Utf8ToWide(line));
            state_.logs.push_back(clean);
            if(state_.logs.size()>max_logs)state_.logs.erase(state_.logs.begin());
            const auto at=clean.find(L" | ");
            UiRecord item{L"",clean,L"",UiSeverity::Info};
            if(at!=std::wstring::npos){item.time=clean.substr(0,at);item.title=clean.substr(at+3);item.detail=L"";}
            state_.notifications.push_back(std::move(item));
            if(state_.notifications.size()>max_records)state_.notifications.erase(state_.notifications.begin());
        }
    }catch(...){ /* History never prevents the application from opening. */ }
}
void AppServices::record(UiSeverity severity,const std::wstring& title,const std::wstring& detail) {
    const auto time=Stamp();
    const auto safe_title=platform::RedactDiagnosticText(title),safe_detail=platform::RedactDiagnosticText(detail);
    const auto line=time+L" | "+safe_title+(safe_detail.empty()?L"":L" — "+safe_detail);
    publish([&](UiState& s){
        s.notifications.push_back({safe_title,safe_detail,time,severity});
        if(s.notifications.size()>max_records)s.notifications.erase(s.notifications.begin());
        s.logs.push_back(line);if(s.logs.size()>max_logs)s.logs.erase(s.logs.begin());
    });
    try {
        const auto file=std::filesystem::path(platform::DataDirectory())/L"operations.log";
        std::lock_guard journal_lock(journal_mutex);
        if(std::filesystem::exists(file)&&std::filesystem::file_size(file)>1024U*1024U) {
            std::error_code ec;auto previous=file;previous+=L".previous";
            std::filesystem::remove(previous,ec);std::filesystem::rename(file,previous,ec);
        }
        std::ofstream out(file,std::ios::binary|std::ios::app);out<<platform::WideToUtf8(line)<<'\n';
    }catch(...){ }
}
void AppServices::localize_dependencies() {
    const auto wifi=text(L"This firmware has no production Wi-Fi management endpoint or discovery contract.",
        L"В этой прошивке нет штатного Wi-Fi-интерфейса управления и контракта обнаружения.");
    const auto pairing=text(L"Import the existing 32-byte owner key. Trusted-PC lists and one-time tokens require firmware support.",
        L"Импортируйте существующий 32-байтный ключ владельца. Список доверенных ПК и одноразовые токены требуют поддержки прошивки.");
    const auto update=text(L"Manual restart mode: a qualified autonomous 60-second rollback is unavailable. Check the risk acknowledgement to permit a verified archive in the inactive slot. Publisher authenticity is not verified; native firmware checks the image profile before staging.",
        L"Режим ручного перезапуска: подтверждённый автоматический откат за 60 секунд недоступен. Галочка принятия риска разрешает установку проверенного архива в неактивный слот. Авторство пакета не подтверждено; профиль образа проверяет штатная прошивка перед записью.");
    const auto boot=text(L"Boot profile listing and selection are not exposed by the production MEAPI contract.",
        L"Штатный MEAPI не предоставляет просмотр и выбор загрузочных профилей.");
    const auto files=text(L"Firmware rejects the files channel. Browsing, transfer, and deletion will be enabled only after a documented firmware API exists.",
        L"Прошивка отклоняет файловый канал. Просмотр, передача и удаление требуют документированного API прошивки.");
    const auto modules=text(L"Module listing and installation have no supported firmware API.",
        L"Штатный API списка и установки модулей пока отсутствует.");
    const auto capabilities=text(L"Implemented: WinUSB EMH1/EMX1, PING, STATUS; with owner key: INFO, A/B status, watchdog observations. No host-controlled recovery timer.",
        L"Реализовано: WinUSB EMH1/EMX1, PING, STATUS; с ключом владельца: INFO, A/B-статус, наблюдения watchdog. Таймер восстановления на ПК не используется.");
    const auto status=offline_?text(L"Offline interface validation — USB disabled",L"Автономная проверка интерфейса — USB отключён"):
        text(L"Not connected",L"Не подключено");
    publish([&](UiState& s){
        s.wifi_note=wifi;s.pairing_note=pairing;s.update_dependency=update;
        s.boot_note=boot;s.files_note=files;s.modules_note=modules;s.capabilities=capabilities;
        if(s.connection==UiConnection::Disconnected)s.status=status;
        s.can_wifi=s.can_pairing_tokens=s.can_boot=s.can_files=s.can_modules=false;
    });
    update_theme_state();
    update_install_gate();
}
void AppServices::clear_update_consent() {
    update_ack_session_=0;update_ack_hash_.clear();observed_ab_.reset();
    publish([](UiState& s){s.update_risk_acknowledged=false;s.can_install_update=false;});
}
void AppServices::update_install_gate() {
    const auto current=snapshot();
    const bool consent=update_candidate_&&current.update_validated&&current.update_risk_acknowledged&&
        update_ack_session_==current.session_epoch&&update_ack_hash_==update_candidate_->archive_sha256;
    const bool known_ab=observed_ab_&&protocol::ab_update_ready(*observed_ab_);
    const bool supported_image=update_candidate_&&protocol::native_nyx_image_compatible(update_candidate_->nyx_image);
    const bool enabled=consent&&!current.gateway_mode&&!offline_&&!settings_.guest_mode&&!current.guest_transition&&
        current.session_epoch!=0&&device_.connected()&&device_.has_key()&&device_.authenticated()&&known_ab&&supported_image;
    publish([&](UiState& s){s.can_install_update=enabled;});
}
void AppServices::install_update(const Request& request) {
    update_install_gate();
    const auto current=snapshot();
    if(!current.can_install_update||!update_candidate_||!observed_ab_||
       request.host_epoch!=current.session_epoch||request.archive_identity!=current.update_archive_identity)
        throw DeviceError(DeviceErrorCode::safety_gate,
            "Installation requires the verified archive, its risk acknowledgement, and the same authenticated owner session");
    const auto expected=*observed_ab_;
    const auto image_hash=platform::Utf8ToWide(update_candidate_->image_hash_text);
    // Consent belongs to one explicit click, not to a preference or retry loop.
    // The immutable verified bytes remain owned by this serial worker.
    clear_update_consent();
    {
        std::lock_guard lock(mutex_);
        if(stopping_||state_.guest_mode||state_.guest_transition||state_.session_epoch!=request.host_epoch)
            throw DeviceError(DeviceErrorCode::safety_gate,"The owner session changed before installation");
    }
    record(UiSeverity::Warning,text(L"Manual-restart update requested",L"Запрошено обновление с ручным перезапуском"),
        text(L"Explicit risk acknowledgement accepted for this operation. Image SHA-256: ",
             L"Принятие риска подтверждено для этой операции. SHA-256 образа: ")+image_hash);
    const auto progress=[this](const ManualUpdateProgress& value) {
        bool cancel=false;
        {std::lock_guard lock(mutex_);cancel=stopping_||state_.guest_mode||state_.guest_transition;}
        if(cancel)device_.cancel();
        std::wstring phase;
        switch(value.phase) {
        case ManualUpdatePhase::validating:phase=text(L"Checking verified image",L"Проверка подготовленного образа");break;
        case ManualUpdatePhase::checking_state:phase=text(L"Checking inactive slot",L"Проверка неактивного слота");break;
        case ManualUpdatePhase::uploading:phase=text(L"Transferring image",L"Передача образа");break;
        case ManualUpdatePhase::staging:phase=text(L"Writing inactive slot",L"Запись неактивного слота");break;
        case ManualUpdatePhase::preflight:phase=text(L"Checking written image",L"Проверка записанного образа");break;
        case ManualUpdatePhase::activating:phase=text(L"Preparing next boot",L"Подготовка следующей загрузки");break;
        case ManualUpdatePhase::verifying:phase=text(L"Reading A/B result",L"Чтение результата A/B");break;
        case ManualUpdatePhase::complete:phase=text(L"Ready for manual restart",L"Готово к ручному перезапуску");break;
        }
        publish([&](UiState& s){s.operation=phase;
            if(value.phase==ManualUpdatePhase::uploading&&value.total)
                s.progress=0.10+0.65*static_cast<double>(value.transferred)/value.total;
            else if(value.phase==ManualUpdatePhase::complete)s.progress=1.0;
            else if(value.phase==ManualUpdatePhase::verifying)s.progress=0.95;
            else if(value.phase==ManualUpdatePhase::activating)s.progress=0.90;
            else if(value.phase==ManualUpdatePhase::preflight)s.progress=0.85;
            else if(value.phase==ManualUpdatePhase::staging)s.progress=0.78;
            else s.progress=0.02;
        });
    };
    try {
        const auto receipt=device_.install_manual_risk(update_candidate_->nyx_image,
            update_candidate_->image_sha256,expected,ManualUpdateRisk::accept_unqualified_rollback,progress);
        observed_ab_=receipt.after;
        const auto result=text(L"Image verified in slot ",L"Образ проверен в слоте ")+SlotName(receipt.target)+
            text(L". Restart the console manually. The next boot is not yet confirmed; automatic recovery is not guaranteed.",
                 L". Перезапустите консоль вручную. Следующая загрузка ещё не подтверждена; автоматическое восстановление не гарантировано.");
        const auto slots=text(L"Confirmed ",L"Подтверждён ")+SlotName(receipt.after.confirmed)+
            text(L"; trial ",L"; пробный ")+SlotName(receipt.after.trial)+
            text(L"; attempts ",L"; попыток ")+std::to_wstring(receipt.after.attempts_remaining);
        publish([&](UiState& s){s.update_result=result;s.progress=1.0;s.can_install_update=false;
            if(!s.guest_transition&&!s.guest_mode&&s.session_epoch==request.host_epoch) {
                s.active_slot=SlotName(receipt.after.running);s.inactive_slot=SlotName(receipt.target);s.slot_state=slots;
            }
        });
        record(UiSeverity::Success,text(L"Update prepared; manual restart required",L"Обновление подготовлено; нужен ручной перезапуск"),result);
    }catch(const DeviceError& error) {
        const bool unknown=error.code()==DeviceErrorCode::indeterminate;
        if(unknown)manual_disconnect_=true;
        const auto result=unknown?
            text(L"The update result is unknown. Automatic retry is disabled. Reconnect explicitly and inspect A/B status before further action. ",
                 L"Результат обновления неизвестен. Автоповтор отключён. Подключитесь вручную и проверьте A/B-статус перед дальнейшими действиями. "):
            text(L"Update did not complete. Accept the risk again only after checking the cause. ",
                 L"Обновление не завершено. Повторно принимайте риск только после проверки причины. ");
        publish([&](UiState& s){s.update_result=result+platform::Utf8ToWide(error.what());s.can_install_update=false;});
        throw;
    }
}
void AppServices::update_theme_state() {
    const auto current=snapshot();
    const bool authorized=!offline_&&!settings_.guest_mode&&!current.guest_transition&&interface_connected()&&
        (gateway_.connected()||device_.has_key());
    const bool received=authorized&&theme_replica_.connected&&theme_replica_.synchronized&&
        theme_replica_.session==current.session_epoch;
    const auto phase=!settings_.sync_console_theme?UiThemeSync::Disabled:received?UiThemeSync::Synced:
        interface_connected()?UiThemeSync::Unsupported:UiThemeSync::Disconnected;
    const auto note=phase==UiThemeSync::Disabled?
        text(L"Using this computer's selected appearance.",L"Используется выбранное оформление компьютера."):
        phase==UiThemeSync::Synced?
        text(L"Console theme received. Changes are applied from versioned owner events.",L"Тема получена от консоли. Изменения применяются по событиям владельца с проверкой версии."):
        phase==UiThemeSync::Unsupported?
        text(L"A verified owner session and the shared-interface firmware extension are required.",
             L"Нужен подтверждённый сеанс владельца и поддержка общего интерфейса в прошивке."):
        text(L"Waiting for a console and a supported theme interface. The selected local appearance remains active.",
             L"Ожидается консоль с поддержкой передачи темы. Используется выбранное локальное оформление.");
    const auto zephyr=received&&(platform_capabilities_.capabilities&EXUI_CAP_ZEPHYR)?
        text(L"Zephyr provider announced by the current owner session.",L"Сеанс владельца подтвердил поставщик Zephyr."):
        text(L"Zephyr runtime provider is unavailable. Its routes remain visible; OS-dependent controls cannot run before the OS starts.",
             L"Поставщик Zephyr недоступен. Маршруты видны, но функции ОС недоступны до запуска её поставщика.");
    publish([&](UiState& s){s.sync_console_theme=settings_.sync_console_theme;
        s.theme_sync=phase;s.theme_sync_note=note;s.console_palette.reset();s.platform_theme.reset();
        s.zephyr_note=zephyr;s.can_zephyr=received&&(platform_capabilities_.capabilities&EXUI_CAP_ZEPHYR);
        s.can_edit_theme=received;s.theme_edit_owned=false;s.platform_capabilities=received?platform_capabilities_.capabilities:0;
        if(received) {
            const auto& source=theme_replica_.observed;UiPlatformTheme theme;
            std::copy(std::begin(source.values.value),std::end(source.values.value),theme.values.begin());
            theme.epoch=source.version.epoch;theme.revision=source.version.revision;theme.saved_revision=source.saved_revision;
            theme.supported_fields=source.supported_fields;theme.editing_origin=source.editing_origin;theme.transaction=source.transaction;
            s.platform_theme=theme;s.theme_edit_owned=source.editing_origin==theme_origin_&&source.editing_origin!=0;
            if(source.editing_origin&&!s.theme_edit_owned)s.can_edit_theme=false;
            if(settings_.sync_console_theme) {
                const auto* p=source.values.value;
                s.console_palette=UiConsolePalette{p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8],p[9],p[10],p[11],p[12],p[13],
                    p[EXUI_THEME_DARK]!=0,L"Exoboot",source.version.revision,current.session_epoch};
            }
        }
    });
}
void AppServices::reset_theme_session() {
    exui_theme_disconnect(&theme_replica_);platform_capabilities_={};theme_probed_=false;
    theme_origin_=theme_request_=theme_transaction_=0;
    watched_parameter_.clear();telemetry_probed_=telemetry_supported_=false;
    clear_update_consent();
}
bool AppServices::interface_connected() const {return gateway_.connected()||device_.connected();}
exui_wire_capabilities AppServices::interface_capabilities(){return gateway_.connected()?gateway_.interface_capabilities():device_.interface_capabilities();}
exui_theme_snapshot AppServices::interface_theme_snapshot(){return gateway_.connected()?gateway_.theme_snapshot():device_.theme_snapshot();}
std::vector<exui_theme_event> AppServices::interface_theme_events(exui_version version){
    const bool editing=theme_origin_&&theme_replica_.observed.editing_origin==theme_origin_;
    const auto origin=editing?theme_origin_:0,transaction=editing?theme_replica_.observed.transaction:0;
    return gateway_.connected()?gateway_.theme_events(version,origin,transaction):device_.theme_events(version,origin,transaction);}
exui_theme_event AppServices::interface_theme_apply(const exui_theme_request& request){return gateway_.connected()?gateway_.theme_apply(request):device_.theme_apply(request);}
void AppServices::connect_gateway(const std::wstring& requested) {
    const auto current=snapshot();
    if(offline_||settings_.guest_mode||current.guest_transition)
        throw DeviceError(DeviceErrorCode::safety_gate,"Guest and offline modes do not open management gateway sessions");
    const auto url=requested.empty()?current.ipmi_url:requested;
    std::wstring error;const auto parsed=platform::ParseLoopbackUrl(url,error);
    if(!parsed)throw DeviceError(DeviceErrorCode::invalid_argument,"IPMI gateway address must be loopback");
    // The existing gateway must remain the only USB session owner while it
    // supplies KVM. Do not let an independent WinUSB generation compete.
    manual_disconnect_=true;selected_path_.clear();device_.disconnect();gateway_.disconnect();reset_theme_session();
    publish([](UiState& s){ClearDeviceSnapshot(s);s.connection=UiConnection::Connecting;});
    gateway_.connect(parsed->url);
    const auto status=text(L"Connected through the existing IPMI gateway",L"Подключено через действующий шлюз IPMI");
    const auto note=text(L"The gateway owns USB and KVM. Shared-interface commands use its existing worker.",
        L"Шлюз владеет USB и KVM. Команды общего интерфейса выполняет его действующий обработчик.");
    bool retire=false;
    {std::lock_guard lock(mutex_);retire=stopping_||state_.guest_transition;
        if(!retire){if(++next_session_epoch_==0)++next_session_epoch_;
            state_.connection=UiConnection::Connected;state_.gateway_mode=true;state_.gateway_note=note;state_.status=status;
            state_.device_name=L"Exoboot / IPMI";state_.session_epoch=next_session_epoch_;state_.ipmi_url=parsed->url;state_.can_query=false;++state_.revision;}}
    if(retire){gateway_.disconnect();return;}
    settings_.ipmi_url=parsed->url;persist_settings();negotiate_theme();record(UiSeverity::Success,status);
}
void AppServices::negotiate_theme() {
    const auto current=snapshot();
    if(offline_||settings_.guest_mode||current.guest_transition||!interface_connected()||(!gateway_.connected()&&!device_.has_key()))return;
    if(theme_probed_)return;
    theme_probed_=true;
    try {
        platform_capabilities_=interface_capabilities();
        if(!(platform_capabilities_.capabilities&EXUI_CAP_THEME))throw DeviceError(DeviceErrorCode::unsupported,"Owner has no theme provider");
        auto source=interface_theme_snapshot();
        if(source.supported_fields!=platform_capabilities_.supported_fields)throw DeviceError(DeviceErrorCode::protocol,"Theme capabilities changed inside one negotiation");
        if(exui_theme_accept_snapshot(&theme_replica_,current.session_epoch,&source)!=EXUI_OK)
            throw DeviceError(DeviceErrorCode::protocol,"Invalid initial theme snapshot");
        if(!theme_origin_&&(BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(&theme_origin_),sizeof(theme_origin_),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0||!theme_origin_))
            throw DeviceError(DeviceErrorCode::unavailable,"Cannot create a theme editor identity");
        const auto note=text(L"Console theme provider negotiated.",L"Поставщик темы консоли согласован.");
        publish([&](UiState& s){s.theme_editor_status=note;});
    }catch(const DeviceError& error) {
        exui_theme_disconnect(&theme_replica_);platform_capabilities_={};
        if(error.code()!=DeviceErrorCode::unsupported)throw;
    }
    update_theme_state();
}
void AppServices::poll_theme() {
    const auto current=snapshot();
    if(offline_||settings_.guest_mode||current.guest_transition||!interface_connected()||!theme_replica_.connected)return;
    bool changed=false;
    try {
        const auto events=interface_theme_events(theme_replica_.observed.version);
        for(const auto& event:events) {
            const auto result=exui_theme_accept_event(&theme_replica_,current.session_epoch,&event);
            if(result==EXUI_RESYNC)throw DeviceError(DeviceErrorCode::resync,"Theme events require a new snapshot");
            if(result!=EXUI_OK)throw DeviceError(DeviceErrorCode::protocol,"Invalid theme event sequence");
            changed=true;
        }
    }catch(const DeviceError& error) {
        if(error.code()==DeviceErrorCode::unsupported||error.code()==DeviceErrorCode::unavailable) {
            // A once-negotiated provider can disappear. Retire its projection
            // instead of keeping Synced and hammering an unavailable endpoint.
            exui_theme_disconnect(&theme_replica_);platform_capabilities_={};
            watched_parameter_.clear();publish([](UiState& s){s.parameter.reset();});
            update_theme_state();throw;
        }
        if(error.code()!=DeviceErrorCode::resync&&error.code()!=DeviceErrorCode::conflict)throw;
        // Reconnection never replays local edits. Negotiate and obtain the
        // owner's latest snapshot before enabling another explicit change.
        platform_capabilities_=interface_capabilities();
        const auto source=interface_theme_snapshot();
        if(exui_theme_accept_snapshot(&theme_replica_,current.session_epoch,&source)!=EXUI_OK)
            throw DeviceError(DeviceErrorCode::protocol,"Invalid resynchronized theme snapshot");
        changed=true;
    }
    if(changed)update_theme_state();
}
void AppServices::change_theme(const Request& request) {
    const auto current=snapshot();
    if(offline_||settings_.guest_mode||current.guest_transition||!interface_connected()||(!gateway_.connected()&&!device_.has_key()))
        throw DeviceError(DeviceErrorCode::safety_gate,"Theme editing requires a connected owner session");
    if(request.action==UiAction::RefreshTheme) {
        theme_probed_=false;negotiate_theme();return;
    }
    if(!request.host_epoch||request.host_epoch!=current.session_epoch)
        throw DeviceError(DeviceErrorCode::conflict,"Connection changed after this edit was queued; it was not sent");
    if(!theme_replica_.synchronized||!theme_origin_)
        throw DeviceError(DeviceErrorCode::unsupported,"The console has no negotiated theme editor");
    if(theme_request_==UINT64_MAX)throw DeviceError(DeviceErrorCode::session_lost,"Theme request sequence exhausted");
    const auto [shown,payload]=VersionedArgument(request.argument);
    if(shown.epoch!=theme_replica_.observed.version.epoch||shown.revision!=theme_replica_.observed.version.revision)
        throw DeviceError(DeviceErrorCode::conflict,"Displayed theme version is stale; refresh before editing");
    exui_theme_request change{};change.expected=shown;change.origin=theme_origin_;change.request_id=++theme_request_;
    change.transaction=theme_replica_.observed.editing_origin==theme_origin_?theme_replica_.observed.transaction:change.request_id;
    change.values=theme_replica_.observed.values;
    const auto parse_number=[](const std::wstring& value,unsigned base,std::uint32_t maximum) {
        if(value.empty()||value.size()>10)throw std::runtime_error("Invalid theme value");
        std::uint64_t result=0;
        for(wchar_t c:value) {
            unsigned digit=c>=L'0'&&c<=L'9'?static_cast<unsigned>(c-L'0'):
                c>=L'a'&&c<=L'f'?static_cast<unsigned>(c-L'a'+10):c>=L'A'&&c<=L'F'?static_cast<unsigned>(c-L'A'+10):base;
            if(digit>=base)throw std::runtime_error("Invalid theme value");
            result=result*base+digit;if(result>maximum)throw std::runtime_error("Theme value is out of range");
        }
        return static_cast<std::uint32_t>(result);
    };
    change.operation=EXUI_THEME_PREVIEW;
    if(request.action==UiAction::PreviewThemeAccent) {
        auto value=payload;if(!value.empty()&&value.front()==L'#')value.erase(value.begin());
        if(value.size()!=6)throw std::runtime_error("Accent must contain six hexadecimal digits");
        change.values.value[EXUI_THEME_ACCENT]=parse_number(value,16,0xffffff);
        change.changed=UINT64_C(1)<<EXUI_THEME_ACCENT;
    }else if(request.action==UiAction::PreviewThemeField) {
        const auto split=payload.find(L':');if(split==std::wstring::npos)throw std::runtime_error("Theme field must be index:value");
        const auto field=parse_number(payload.substr(0,split),10,EXUI_THEME_FIELD_COUNT-1);
        const auto value=parse_number(payload.substr(split+1),10,0xffffffffu);
        if(exui_theme_validate(field,value)!=EXUI_OK)throw std::runtime_error("Unsupported or invalid theme field value");
        change.values.value[field]=value;change.changed=UINT64_C(1)<<field;
    }else if(request.action==UiAction::PreviewThemePreset) {
        exui_theme_values preset;
        if(payload==L"obsidian")exui_theme_defaults(&preset);
        else if(payload.starts_with(L"hue:")) {
            const auto hue=parse_number(payload.substr(4),10,359);
            const auto background=change.values.value[EXUI_THEME_LEGACY_BG];
            if(exui_theme_from_legacy(&preset,background,hue)!=EXUI_OK)throw std::runtime_error("Invalid theme preset");
        }else throw std::runtime_error("Unknown original Exoboot preset");
        change.values=preset;change.changed=theme_replica_.observed.supported_fields;
    }else if(request.action==UiAction::SaveConsoleTheme)change.operation=EXUI_THEME_SAVE;
    else if(request.action==UiAction::CancelConsoleTheme)change.operation=EXUI_THEME_CANCEL;
    else if(request.action==UiAction::RestoreConsoleTheme)change.operation=EXUI_THEME_RESTORE;
    else throw std::runtime_error("Unknown theme operation");
    if((change.changed&~theme_replica_.observed.supported_fields)!=0)
        throw DeviceError(DeviceErrorCode::unsupported,"The console renderer does not support this dynamic field");
    bool own_accepted=false;
    try {
        const auto event=interface_theme_apply(change);
        if(event.origin!=change.origin||event.request_id!=change.request_id||event.transaction!=change.transaction||
           event.operation!=change.operation||event.version.epoch!=change.expected.epoch||
           change.expected.revision==UINT64_MAX||event.version.revision!=change.expected.revision+1u)
            throw DeviceError(DeviceErrorCode::indeterminate,
                "Theme write receipt did not identify the submitted operation; reconnect and read the owner state");
        if(change.operation==EXUI_THEME_PREVIEW) {
            if(event.changed&~change.changed)
                throw DeviceError(DeviceErrorCode::indeterminate,"Theme receipt changed fields outside the submitted preview");
            for(unsigned field=0;field<EXUI_THEME_FIELD_COUNT;++field) {
                const auto bit=UINT64_C(1)<<field;
                if(!(change.changed&bit))continue;
                const auto actual=event.changed&bit?event.values.value[field]:theme_replica_.observed.values.value[field];
                if(actual!=change.values.value[field])
                    throw DeviceError(DeviceErrorCode::indeterminate,"Theme receipt does not confirm the requested preview value");
            }
        }
        const auto accepted=exui_theme_accept_event(&theme_replica_,current.session_epoch,&event);
        if(accepted!=EXUI_OK)throw DeviceError(DeviceErrorCode::indeterminate,
            "Theme mutation receipt contradicts the owner state; reconnect and read the current theme");
        const auto note=text(L"Owner accepted theme revision ",L"Владелец подтвердил версию темы ")+std::to_wstring(event.version.revision);
        own_accepted=true;
        publish([&](UiState& s){s.theme_editor_status=note;});
    }catch(const DeviceError& error) {
        if(error.code()!=DeviceErrorCode::conflict&&error.code()!=DeviceErrorCode::resync&&error.code()!=DeviceErrorCode::busy)throw;
        if(!interface_connected())throw;
        if(error.code()==DeviceErrorCode::resync)platform_capabilities_=interface_capabilities();
        const auto source=interface_theme_snapshot();
        if(exui_theme_accept_snapshot(&theme_replica_,current.session_epoch,&source)!=EXUI_OK)throw;
        const auto note=text(L"Another editor changed the theme. Current owner state was refreshed; your change was not replayed.",
            L"Другой редактор изменил тему. Получено актуальное состояние владельца; ваша правка повторно не отправлялась.");
        publish([&](UiState& s){s.theme_editor_status=note;});
        record(UiSeverity::Warning,text(L"Theme conflict",L"Конфликт темы"),note);
    }
    update_theme_state();
    if(own_accepted)publish([&](UiState& s){if(s.session_epoch==request.host_epoch&&!s.guest_transition)++s.theme_write_receipt;});
}
void AppServices::read_parameter(const std::string& id) {
    const auto current=snapshot();const auto* feature=exui_find_feature(&feature_registry_,id.c_str());
    if(!feature)throw DeviceError(DeviceErrorCode::invalid_argument,"Unknown registered parameter");
    UiParameter result;result.id=id;result.type=feature->type;result.session_epoch=current.session_epoch;
    result.status=text(L"Connect an authenticated owner session to read this parameter.",L"Для чтения параметра подключите подтверждённый сеанс владельца.");
    if(!offline_&&!settings_.guest_mode&&!current.guest_transition&&interface_connected()&&theme_replica_.synchronized) {
        try {
            auto observed=gateway_.connected()?gateway_.feature_read(id):device_.feature_read(id);
            if(exui_validate(feature,&observed.value)!=EXUI_OK)throw DeviceError(DeviceErrorCode::protocol,"Owner parameter violates its shared schema");
            result.number=observed.value.number;result.text=platform::Utf8ToWide(observed.value.text);
            result.epoch=observed.version.epoch;result.revision=observed.version.revision;result.available=true;
            const exui_access access{EXUI_ENV_DESKTOP,platform_capabilities_.capabilities,EXUI_PERM_READ|EXUI_PERM_CONFIGURE|EXUI_PERM_OWNER,current.session_epoch,static_cast<std::uint8_t>(current.can_zephyr)};
            result.writable=exui_available(feature,&access,1)==EXUI_OK;
            result.status=result.writable?text(L"Owner value; changes use the original handler.",L"Значение владельца; изменение выполняет исходный обработчик."):
                text(L"This operation requires its native console context.",L"Для этой операции требуется исходный интерфейс консоли.");
        }catch(const DeviceError& error) {
            if(error.code()!=DeviceErrorCode::unsupported&&error.code()!=DeviceErrorCode::unavailable)throw;
            result.status=platform::Utf8ToWide(error.what());
        }
    }
    publish([&](UiState& s){if(!s.guest_transition&&s.session_epoch==current.session_epoch)s.parameter=result;});
}
void AppServices::change_parameter(const Request& request) {
    const auto current=snapshot();
    if(!request.host_epoch||request.host_epoch!=current.session_epoch||offline_||settings_.guest_mode||current.guest_transition||
       !interface_connected()||!theme_replica_.synchronized||!theme_origin_)
        throw DeviceError(DeviceErrorCode::safety_gate,"The parameter edit belongs to an unavailable owner session");
    const auto [shown,payload]=VersionedArgument(request.argument);const auto equal=payload.find(L'=');
    if(equal==std::wstring::npos)throw std::runtime_error("Parameter change must contain its stable ID");
    const auto id=platform::WideToUtf8(payload.substr(0,equal));const auto* feature=exui_find_feature(&feature_registry_,id.c_str());
    if(!feature||!current.parameter||current.parameter->id!=id||!current.parameter->available||
       current.parameter->epoch!=shown.epoch||current.parameter->revision!=shown.revision)
        throw DeviceError(DeviceErrorCode::conflict,"Displayed parameter version is stale; read it again");
    const exui_access access{EXUI_ENV_DESKTOP,platform_capabilities_.capabilities,EXUI_PERM_READ|EXUI_PERM_CONFIGURE|EXUI_PERM_OWNER,current.session_epoch,static_cast<std::uint8_t>(current.can_zephyr)};
    if(exui_available(feature,&access,1)!=EXUI_OK)throw DeviceError(DeviceErrorCode::denied,"This parameter requires its native confirmation context");
    if(theme_request_==UINT64_MAX)throw DeviceError(DeviceErrorCode::session_lost,"Request sequence exhausted");
    exui_change change{};change.expected=shown;change.origin=theme_origin_;change.request_id=++theme_request_;change.value.type=feature->type;
    auto number=payload.substr(equal+1);bool negative=!number.empty()&&number.front()==L'-';if(negative)number.erase(number.begin());
    const auto magnitude=Decimal64(number);
    if(magnitude>static_cast<std::uint64_t>(INT64_MAX))throw std::runtime_error("Parameter integer is out of range");
    change.value.number=negative?-static_cast<std::int64_t>(magnitude):static_cast<std::int64_t>(magnitude);
    if(exui_validate(feature,&change.value)!=EXUI_OK)throw std::runtime_error("Parameter fails its shared validation rule");
    try {
        const auto applied=gateway_.connected()?gateway_.feature_change(id,change):device_.feature_change(id,change);
        if(applied.epoch!=shown.epoch||applied.revision<shown.revision)
            throw DeviceError(DeviceErrorCode::indeterminate,"The owner returned an inconsistent write version; reconnect and read its current state");
    }catch(const DeviceError& error) {
        if(error.code()!=DeviceErrorCode::conflict)throw;
        read_parameter(id);
        record(UiSeverity::Warning,text(L"Parameter conflict",L"Конфликт параметра"),
            text(L"The owner value changed. Refreshed without replaying your write.",L"Значение владельца изменилось. Данные обновлены без повторной записи."));return;
    }
    read_parameter(id);
    publish([&](UiState& s){if(s.session_epoch==request.host_epoch&&!s.guest_transition)++s.parameter_write_receipt;});
}
void AppServices::layout_webview(HWND parent,const RECT& bounds,bool visible) {
    notification_window_.store(parent);
    parent_=parent;web_bounds_=bounds;web_visible_=visible;
    if(!parent){webview_.close();return;}
    webview_.resize(bounds);webview_.show(visible);
}
void AppServices::dispatch(UiAction action,const std::wstring& argument) {
    if(action==UiAction::OpenIpmi) {
        const auto current=snapshot();
        if(current.guest_mode||current.guest_transition) {
            record(UiSeverity::Warning,L"IPMI",text(L"Guest mode does not open management gateways: their read-only behavior cannot be enforced.",
                L"Гостевой режим не открывает шлюзы управления: для них нельзя гарантировать только чтение."));return;
        }
        if(device_.connected()&&!current.gateway_mode) {
            record(UiSeverity::Warning,L"IPMI",text(L"Connect through the IPMI gateway first so it is the only USB/KVM session owner.",
                L"Сначала подключитесь через IPMI, чтобы шлюз был единственным владельцем сеанса USB/KVM."));return;
        }
        const auto url=argument.empty()?current.ipmi_url:argument;
        std::wstring error;auto parsed=platform::ParseLoopbackUrl(url,error);
        if(!parsed){record(UiSeverity::Error,text(L"IPMI address",L"Адрес IPMI"),error);return;}
        if(!parent_){record(UiSeverity::Error,L"IPMI",text(L"Window is not ready",L"Окно ещё не готово"));return;}
        publish([&](UiState& s){s.ipmi_url=parsed->url;s.ipmi_ready=false;});
        const auto callback=[this](WebViewState state,const std::wstring& status){
            publish([&](UiState& s){s.ipmi_ready=state==WebViewState::Ready;s.ipmi_status=status;});
            if(state==WebViewState::Error||state==WebViewState::MissingRuntime)record(UiSeverity::Warning,L"IPMI",status);
        };
        webview_.open(parent_,web_bounds_,parsed->url,callback);webview_.show(web_visible_);
        // Persist through the serial worker; the UI never writes settings.
        {std::lock_guard lock(mutex_);if(!stopping_&&queue_.size()<32)queue_.push_back({UiAction::OpenIpmi,parsed->url,state_.session_epoch,{}});}
        ready_.notify_one();return;
    }
    const bool guest_change=action==UiAction::SetGuestMode;
    if(guest_change&&argument!=L"0"&&argument!=L"1") {
        record(UiSeverity::Warning,text(L"Guest mode",L"Гостевой режим"),text(L"Invalid mode value.",L"Некорректное значение режима."));return;
    }
    bool full=false;
    {std::lock_guard lock(mutex_);
        if(stopping_)return;
        if(guest_change&&!state_.guest_transition&&((argument==L"1")==state_.guest_mode))return;
        if(action==UiAction::RefreshStatus||action==UiAction::RefreshDevices) {
            if(std::any_of(queue_.begin(),queue_.end(),[&](auto& r){return r.action==action;}))return;
        }
        full=queue_.size()>=32;
        if(!full) {
            queue_.push_back({action,argument,state_.session_epoch,state_.update_archive_identity});
            if(guest_change){state_.guest_transition=true;state_.update_risk_acknowledged=false;state_.can_install_update=false;++state_.revision;}
        }
    }
    if(full)record(UiSeverity::Warning,text(L"Operation queue is full",L"Очередь операций заполнена"));
    else {
        if(guest_change) {
            // WebView belongs to this UI thread. Close it immediately and block
            // reopening until the serial worker completes every mode request.
            webview_.close();
            device_.cancel();
            publish([](UiState& s){s.ipmi_ready=false;s.ipmi_status.clear();});
        }
        ready_.notify_one();
    }
}
void AppServices::run() {
    try {
        if(!offline_&&!settings_.guest_mode) {
            platform::AdminKey key;std::wstring error;
            if(platform::LoadAdminKey(key,error))device_.set_key(key.bytes());
            else if(!error.empty())record(UiSeverity::Warning,text(L"Owner key",L"Ключ владельца"),error);
            publish([&](UiState& s){s.key_imported=device_.has_key();});
        } // The temporary plaintext copy is wiped before the worker event loop.
        auto next_status=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        for(;;) {
            Request request;bool work=false;
            {std::unique_lock lock(mutex_);
                const auto interval=theme_replica_.connected?std::chrono::milliseconds(20):std::chrono::milliseconds(5000);
                ready_.wait_for(lock,interval,[&]{return stopping_||!queue_.empty();});
                if(stopping_)break;
                if(!queue_.empty()){request=std::move(queue_.front());queue_.pop_front();work=true;}
            }
            try {
                if(work){
                    publish([](UiState& s){s.busy=true;s.progress.reset();});
                    execute(request);
                    publish([](UiState& s){s.busy=false;s.operation.clear();});
                }
                if(!offline_&&interface_connected()&&theme_replica_.connected)poll_theme();
                const auto now=std::chrono::steady_clock::now();
                if(!watched_parameter_.empty()&&interface_connected()&&now>=next_parameter_poll_) {
                    read_parameter(watched_parameter_);next_parameter_poll_=now+std::chrono::milliseconds(250);
                }
                if(!work&&now>=next_status&&!offline_&&device_.connected()) {
                    refresh(false);next_status=now+std::chrono::seconds(5);
                }
                else if(!work&&now>=next_status&&!offline_&&!interface_connected()&&!settings_.guest_mode&&!snapshot().guest_transition&&settings_.auto_reconnect&&!manual_disconnect_&&!selected_path_.empty()) {
                    const auto devices=DeviceClient::enumerate();
                    if(std::any_of(devices.begin(),devices.end(),[&](auto& d){return d.path==selected_path_;}))connect(selected_path_,true);
                    next_status=now+std::chrono::seconds(5);
                }
            }catch(const DeviceError& e){handle_device_error(e);}
            catch(const std::exception& e){
                const auto message=platform::Utf8ToWide(e.what());
                publish([&](UiState& s){s.busy=false;s.operation.clear();s.progress.reset();});
                record(UiSeverity::Error,text(L"Operation failed",L"Операция не выполнена"),message);
            }
            if(work&&request.action==UiAction::SetGuestMode) {
                std::lock_guard lock(mutex_);
                state_.guest_transition=std::any_of(queue_.begin(),queue_.end(),[](const auto& queued){return queued.action==UiAction::SetGuestMode;});
                ++state_.revision;
            }
        }
    }catch(const std::exception& e){
        record(UiSeverity::Error,text(L"Background service stopped",L"Фоновая служба остановлена"),platform::Utf8ToWide(e.what()));
        publish([](UiState& s){s.busy=false;s.connection=UiConnection::Error;});
    }
    device_.disconnect();gateway_.disconnect();device_.clear_key();
}
void AppServices::discover() {
    if(offline_)throw DeviceError(DeviceErrorCode::safety_gate,"Native USB is disabled for offline UI validation");
    const bool was_connected=interface_connected();
    publish([&](UiState& s){if(!was_connected)s.connection=UiConnection::Discovering;});
    const auto found=DeviceClient::enumerate();std::vector<UiDevice> list;
    for(auto& d:found)list.push_back({d.path,d.display_name,L"WinUSB / MEAPI"});
    const auto message=found.empty()?text(L"No Exoboot WinUSB devices found",L"Устройства Exoboot WinUSB не найдены"):
        text(L"Select an Exoboot device",L"Выберите устройство Exoboot");
    publish([&](UiState& s){s.devices=std::move(list);if(!was_connected){s.connection=UiConnection::Disconnected;s.status=message;}});
}
void AppServices::connect(const std::wstring& path,bool reconnect) {
    if(offline_)throw DeviceError(DeviceErrorCode::safety_gate,"Native USB is disabled for offline UI validation");
    if(snapshot().guest_transition)throw DeviceError(DeviceErrorCode::safety_gate,"Wait for the guest-mode change to finish");
    if(gateway_.connected())throw DeviceError(DeviceErrorCode::safety_gate,"Disconnect Companion from the IPMI gateway and release its USB session before using direct USB");
    {std::lock_guard lock(mutex_);if(stopping_)return;}
    if(path.empty())throw std::runtime_error("Select a discovered device before connecting");
    const auto found=DeviceClient::enumerate();
    const auto match=std::find_if(found.begin(),found.end(),[&](auto& d){return d.path==path;});
    if(match==found.end())throw std::runtime_error("The selected WinUSB interface is no longer available");
    record(UiSeverity::Info,reconnect?text(L"Automatic USB reconnect requested",L"Запрошено автоматическое USB-переподключение"):
        text(L"USB connection requested from the interface",L"Из интерфейса запрошено USB-подключение"));
    const auto status=text(L"Connecting",L"Подключение");
    gateway_.disconnect();
    publish([&](UiState& s){ClearDeviceSnapshot(s);s.connection=UiConnection::Connecting;s.status=status;});
    reset_theme_session();
    {std::lock_guard lock(mutex_);if(stopping_)return;}
    device_.connect(path);
    const auto connected=settings_.guest_mode?text(L"Connected over USB — guest mode",L"Подключено по USB — гостевой режим"):
        text(L"Connected over USB",L"Подключено по USB");
    bool retire_connection=false;
    {
        // Selection persistence and an accepted mode-change intent share this
        // commit point. A connection interrupted by that intent cannot be saved.
        std::lock_guard lock(mutex_);
        retire_connection=stopping_||state_.guest_transition;
        if(!retire_connection) {
            selected_path_=path;manual_disconnect_=false;
            if(!settings_.guest_mode)settings_.preferred_device=path;
            if(++next_session_epoch_==0)++next_session_epoch_;
            state_.connection=UiConnection::Connected;state_.can_query=true;state_.status=connected;
            state_.device_name=match->display_name;state_.selected_device=path;state_.session_epoch=next_session_epoch_;++state_.revision;
        }
    }
    if(retire_connection){device_.disconnect();return;}
    update_theme_state();
    if(!settings_.guest_mode)persist_settings();
    record(UiSeverity::Success,connected);
    refresh(true);
    negotiate_theme();
}
void AppServices::refresh(bool privileged) {
    if(offline_)throw DeviceError(DeviceErrorCode::safety_gate,"Native USB is disabled for offline UI validation");
    if(!device_.connected())throw DeviceError(DeviceErrorCode::unavailable,"No console connected");
    const auto start=std::chrono::steady_clock::now();
    const auto ping=device_.ping();const auto basic=device_.status();
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    const auto sd=basic.sd_mounted?text(L"SD mounted",L"SD подключена"):text(L"SD not mounted",L"SD не подключена");
    const auto basic_text=L"PING protocol="+std::to_wstring(ping.protocol_version)+L" | chip="+HexWord(basic.chip_id)+L" | "+sd;
    const auto poll_label=text(L"USB poll (PING + STATUS)",L"USB-опрос (PING + STATUS)");
    publish([&](UiState& s){
        s.storage=sd;s.connection=UiConnection::Connected;s.can_query=true;s.meapi_result=basic_text;
        s.latency_history.push_back(ms);if(s.latency_history.size()>80)s.latency_history.erase(s.latency_history.begin());
        s.telemetry={{poll_label,std::to_wstring(static_cast<unsigned>(ms)),L"ms"},{L"Chip ID",HexWord(basic.chip_id),L""}};
    });
    if(privileged&&!settings_.guest_mode&&!snapshot().guest_transition&&device_.has_key()) {
        const auto info=device_.info();const auto ab=device_.ab_status();
        observed_ab_=ab;
        // Implementation revision is deliberately not assigned to firmware.
        const auto detail=basic_text+L"\nMEAPI implementation revision="+std::to_wstring(info.implementation_revision)+
            L" | route="+std::to_wstring(info.ui_route);
        const auto slot_status=text(L"Confirmed ",L"Подтверждён ")+SlotName(ab.confirmed)+
            text(L"; trial ",L"; пробный ")+SlotName(ab.trial)+text(L"; attempts ",L"; попыток ")+std::to_wstring(ab.attempts_remaining);
        publish([&](UiState& s){s.meapi_result=detail;s.active_slot=SlotName(ab.running);
            s.inactive_slot=ab.running==Slot::a?L"B":ab.running==Slot::b?L"A":L"—";s.slot_state=slot_status;});
    }
    refresh_telemetry();
    update_install_gate();
}
void AppServices::refresh_telemetry() {
    const auto current=snapshot();
    if(offline_||settings_.guest_mode||current.guest_transition||!device_.connected()||!device_.has_key()||
       (telemetry_probed_&&!telemetry_supported_))return;
    telemetry_probed_=true;
    try {
        const auto observed=device_.telemetry_snapshot();telemetry_supported_=true;
        const wchar_t* en[]={L"SoC temperature",L"Battery voltage",L"Battery current",L"Battery power",L"UI time",
            L"PCB temperature",L"CPU clock",L"System clock",L"Memory clock"};
        const wchar_t* ru[]={L"Температура SoC",L"Напряжение аккумулятора",L"Ток аккумулятора",L"Мощность аккумулятора",L"Время UI",
            L"Температура платы",L"Частота CPU",L"Системная частота",L"Частота памяти"};
        const wchar_t* units[]={L"°C",L"V",L"A",L"W",L"ms",L"°C",L"MHz",L"MHz",L"MHz"};
        constexpr double divisors[]={100.0,1000.0,1000000.0,1000.0,1000.0,1.0,1000.0,1000.0,1000.0};
        std::vector<UiMetric> metrics;std::optional<double> temperature;
        for(std::size_t index=0;index<kTelemetryV1Count;++index) {
            const auto metric=static_cast<TelemetryMetric>(index);
            const auto raw=observed.FreshRaw(metric,observed.device_ms);
            std::wstring value;
            if(raw) {
                std::wostringstream formatted;formatted<<std::fixed<<std::setprecision(2)<<static_cast<double>(*raw)/divisors[index];value=formatted.str();
                if(metric==TelemetryMetric::SocCentiCelsius)temperature=static_cast<double>(*raw)/100.0;
            }else if(observed.metrics[index].state==TelemetryState::Failed)value=text(L"Read failed",L"Ошибка чтения");
            else if(observed.metrics[index].state==TelemetryState::Unobserved)value=text(L"No observation",L"Нет измерения");
            else value=text(L"Stale observation",L"Устаревшее измерение");
            metrics.push_back({text(en[index],ru[index]),value,raw?units[index]:L""});
        }
        publish([&](UiState& s){
            if(s.guest_transition||s.guest_mode||s.session_epoch!=current.session_epoch)return;
            s.temperature_c=temperature;
            if(temperature){s.temperature_history.push_back(*temperature);if(s.temperature_history.size()>160)s.temperature_history.erase(s.temperature_history.begin());}
            s.telemetry.insert(s.telemetry.end(),metrics.begin(),metrics.end());
        });
    }catch(const DeviceError& error) {
        if(error.code()!=DeviceErrorCode::unsupported)throw;
        telemetry_supported_=false;
        publish([](UiState& s){s.temperature_c.reset();});
    }
}
void AppServices::handle_device_error(const DeviceError& e) {
    const bool lost=!interface_connected()||e.code()==DeviceErrorCode::transport||e.code()==DeviceErrorCode::timeout||
        e.code()==DeviceErrorCode::session_lost||e.code()==DeviceErrorCode::protocol||e.code()==DeviceErrorCode::cancelled||e.code()==DeviceErrorCode::indeterminate;
    if(e.code()==DeviceErrorCode::indeterminate)manual_disconnect_=true;
    if(lost){device_.disconnect();gateway_.disconnect();}
    if(lost||e.code()==DeviceErrorCode::denied||e.code()==DeviceErrorCode::authentication_required)reset_theme_session();
    const auto message=platform::Utf8ToWide(e.what());
    publish([&](UiState& s){s.busy=false;s.progress.reset();s.operation.clear();
        if(lost){ClearDeviceSnapshot(s);s.connection=UiConnection::Error;s.status=message;}
        else if(e.code()==DeviceErrorCode::denied||e.code()==DeviceErrorCode::authentication_required)
            ClearPrivilegedSnapshot(s);
    });
    record(UiSeverity::Warning,text(L"Device operation",L"Операция с консолью"),message);
    update_theme_state();
}
void AppServices::persist_settings() {
    std::wstring error;if(!platform::SaveSettings(settings_,error))record(UiSeverity::Warning,text(L"Settings not saved",L"Настройки не сохранены"),error);
}
void AppServices::execute(const Request& r) {
    const bool restricted=offline_||settings_.guest_mode||snapshot().guest_transition;
    if(restricted&&r.action==UiAction::SetAutostart) {
        record(UiSeverity::Warning,text(L"Autostart",L"Автозапуск"),
            text(L"Offline validation and guest mode do not change Windows startup settings.",
                 L"Автономная проверка и гостевой режим не меняют настройки автозапуска Windows."));
        return;
    }
    if(restricted&&(r.action==UiAction::ImportPairingKey||r.action==UiAction::ClearPairingKey)) {
        record(UiSeverity::Warning,text(L"Owner key",L"Ключ владельца"),
            text(L"Offline validation and guest mode do not read, import, or remove saved credentials.",
                 L"Автономная проверка и гостевой режим не читают, не импортируют и не удаляют сохранённые ключи."));
        return;
    }
    switch(r.action) {
    case UiAction::RefreshDevices:discover();break;
    case UiAction::ConnectDevice:connect(r.argument);break;
    case UiAction::ConnectGateway:connect_gateway(r.argument);break;
    case UiAction::Disconnect:
        manual_disconnect_=true;device_.disconnect();gateway_.disconnect();reset_theme_session();
        publish([](UiState& s){ClearDeviceSnapshot(s);s.connection=UiConnection::Disconnected;});
        localize_dependencies();record(UiSeverity::Info,text(L"Disconnected",L"Отключено"));break;
    case UiAction::RefreshStatus:case UiAction::QueryStorage:case UiAction::QuerySlots:
        refresh(true);break;
    case UiAction::QueryTelemetry: {
        refresh(true);
        if(!settings_.guest_mode&&!snapshot().guest_transition&&device_.has_key()) {
            const auto watchdog=device_.watchdog_status();
            const auto polls=text(L"Watchdog polls",L"Опросы watchdog");
            const auto overruns=text(L"Poll overruns",L"Превышения времени опроса");
            const auto maximum=text(L"Maximum poll",L"Максимальный опрос");
            publish([&](UiState& s){s.telemetry.push_back({polls,std::to_wstring(watchdog.completed_polls),L""});
                s.telemetry.push_back({overruns,std::to_wstring(watchdog.overruns),L""});
                s.telemetry.push_back({maximum,std::to_wstring(watchdog.max_poll_ms),L"ms"});});
        }
        break;
    }
    case UiAction::QueryCapabilities:localize_dependencies();if(device_.connected()){refresh(true);negotiate_theme();}break;
    case UiAction::OpenIpmi: {
        // Persist an explicitly validated loopback URL; never starts network I/O.
        std::wstring error;auto url=platform::ParseLoopbackUrl(r.argument,error);
        if(!url){record(UiSeverity::Warning,L"IPMI",error);break;}
        settings_.ipmi_url=url->url;persist_settings();break;
    }
    case UiAction::ImportPairingKey: {
        std::wstring error;if(!platform::ImportAdminKey(r.argument,error)){record(UiSeverity::Error,text(L"Key import failed",L"Ключ не импортирован"),error);break;}
        // Persistence succeeded: retire the previous in-memory authorization
        // even if decrypting the newly saved key subsequently fails.
        device_.clear_key();reset_theme_session();publish([](UiState& s){ClearPrivilegedSnapshot(s);s.key_imported=false;});
        update_theme_state();
        platform::AdminKey key;if(!platform::LoadAdminKey(key,error))throw std::runtime_error("Cannot load imported owner key");
        device_.set_key(key.bytes());publish([](UiState& s){s.key_imported=true;});
        record(UiSeverity::Success,text(L"Owner key imported",L"Ключ владельца импортирован"),
            text(L"Protected for this Windows user by DPAPI. Console pairing was not modified.",L"Защищён DPAPI для текущего пользователя Windows. Сопряжение консоли не изменялось."));break;
    }
    case UiAction::ClearPairingKey: {
        std::wstring error;if(!platform::ClearAdminKey(error)){record(UiSeverity::Error,text(L"Cannot clear key",L"Не удалось удалить ключ"),error);break;}
        device_.clear_key();reset_theme_session();publish([](UiState& s){ClearPrivilegedSnapshot(s);s.key_imported=false;});
        update_theme_state();
        record(UiSeverity::Info,text(L"Local key removed",L"Локальный ключ удалён"));break;
    }
    case UiAction::ChooseUpdateArchive:
        update_candidate_.reset();clear_update_consent();
        publish([&](UiState& s){s.update_archive=r.argument;s.update_validated=false;s.update_result.clear();s.update_archive_identity.clear();s.can_install_update=false;});break;
    case UiAction::ValidateUpdateArchive: {
        const auto path=r.argument.empty()?snapshot().update_archive:r.argument;
        update_candidate_.reset();clear_update_consent();
        publish([&](UiState& s){s.update_archive=path;s.update_validated=false;s.update_archive_identity.clear();s.update_result.clear();s.operation=L"SHA-256 / ZIP";});
        try {
            auto package=ReadAndValidatePackage(path,[this](double value){publish([&](UiState& s){s.progress=value;});});
            auto result=text(L"Structure and checksums verified. Profile: ",L"Структура и контрольные суммы проверены. Профиль: ")+
                platform::Utf8ToWide(package.profile)+L"\nSHA-256: "+platform::Utf8ToWide(package.image_hash_text)+
                L"\nCommit: "+platform::Utf8ToWide(package.source_commit);
            if(!protocol::native_nyx_image_compatible(package.nyx_image))
                result+=text(L"\nThis updater supports Native images only; this profile cannot be installed.",
                             L"\nЭтот установщик поддерживает только Native; данный профиль установить нельзя.");
            const auto identity=platform::Utf8ToWide(package.archive_sha256);
            update_candidate_=std::move(package);
            publish([&](UiState& s){s.update_validated=true;s.update_archive_identity=identity;s.update_result=result;s.can_install_update=false;});
            record(UiSeverity::Success,text(L"Archive integrity verified",L"Целостность архива проверена"),
                text(L"Accept the manual-restart risk and connect as the owner to install. The native firmware checks the target profile.",L"Для установки подтвердите риск ручного перезапуска и подключитесь как владелец. Профиль назначения проверяет штатная прошивка."));
        }catch(const std::exception& e){const auto message=platform::Utf8ToWide(e.what());
            publish([&](UiState& s){s.update_result=message;s.update_validated=false;s.progress.reset();});throw;}
        if(!offline_&&!settings_.guest_mode&&!snapshot().guest_transition&&device_.connected()&&device_.has_key())refresh(true);
        break;
    }
    case UiAction::SetUpdateRiskAcknowledged: {
        if(r.argument!=L"0"&&r.argument!=L"1")throw std::runtime_error("Invalid update consent value");
        const auto current=snapshot();
        if(r.argument==L"0"){update_ack_session_=0;update_ack_hash_.clear();publish([](UiState& s){s.update_risk_acknowledged=false;});update_install_gate();break;}
        if(!update_candidate_||!current.update_validated||current.update_archive_identity!=r.archive_identity||
           current.session_epoch!=r.host_epoch||current.guest_mode||current.guest_transition)
            throw std::runtime_error("Validate the selected archive in the current session before accepting the update risk");
        if(!offline_&&device_.connected()&&device_.has_key())refresh(true);
        if(snapshot().session_epoch!=r.host_epoch||snapshot().guest_transition)
            throw DeviceError(DeviceErrorCode::safety_gate,"The session changed while confirming the update risk");
        update_ack_session_=current.session_epoch;update_ack_hash_=update_candidate_->archive_sha256;
        publish([](UiState& s){s.update_risk_acknowledged=true;});update_install_gate();break;
    }
    case UiAction::InstallUpdate:install_update(r);break;
    case UiAction::ExportDiagnostics: {
        const auto s=snapshot();std::wstring error;
        const auto metadata=L"Exoboot Companion 0.2.0-integration-preview\nFirmware reference: "+platform::Utf8ToWide(firmware_reference)+
            L"\nPhysical device acceptance: NOT PERFORMED\nAutonomous 60-second rollback: NOT AVAILABLE\n"+s.meapi_result;
        if(!platform::ExportDiagnostics(r.argument,metadata,s.logs,error)){record(UiSeverity::Error,text(L"Export failed",L"Ошибка экспорта"),error);break;}
        record(UiSeverity::Success,text(L"Diagnostics exported",L"Диагностика экспортирована"));break;
    }
    case UiAction::ClearNotifications:
        publish([](UiState& s){s.notifications.clear();s.logs.clear();});
        {std::lock_guard journal_lock(journal_mutex);
            const auto path=std::filesystem::path(platform::DataDirectory())/L"operations.log";
            std::ofstream out(path,std::ios::trunc);std::error_code ec;
            auto previous=path;previous+=L".previous";std::filesystem::remove(previous,ec);}
        break;
    case UiAction::SetTheme:
        if(r.argument!=L"light"&&r.argument!=L"dark"&&r.argument!=L"system")throw std::runtime_error("Invalid theme");
        settings_.theme=r.argument==L"dark"?platform::Theme::Dark:r.argument==L"light"?platform::Theme::Light:platform::Theme::System;
        publish([&](UiState& s){s.theme=r.argument==L"dark"?UiTheme::Dark:r.argument==L"light"?UiTheme::Light:UiTheme::System;});persist_settings();break;
    case UiAction::SetLanguage:
        if(r.argument!=L"ru"&&r.argument!=L"en")throw std::runtime_error("Invalid language");
        settings_.language=r.argument==L"ru"?platform::Language::Russian:platform::Language::English;
        publish([&](UiState& s){s.language=r.argument==L"ru"?UiLanguage::Russian:UiLanguage::English;});localize_dependencies();persist_settings();break;
    case UiAction::SetAutostart: {
        std::wstring error;const bool enabled=r.argument==L"1";
        if(!platform::SetAutostart(enabled,error)){record(UiSeverity::Error,text(L"Autostart",L"Автозапуск"),error);break;}
        settings_.autostart=enabled;publish([&](UiState& s){s.autostart=enabled;});persist_settings();break;
    }
    case UiAction::SetReconnect:settings_.auto_reconnect=r.argument==L"1";publish([&](UiState& s){s.auto_reconnect=settings_.auto_reconnect;});persist_settings();break;
    case UiAction::SetMinimizeToTray:settings_.minimize_to_tray=r.argument==L"1";publish([&](UiState& s){s.minimize_to_tray=settings_.minimize_to_tray;});persist_settings();break;
    case UiAction::SetThemeSync:
        settings_.sync_console_theme=r.argument==L"1";
        if(settings_.sync_console_theme)negotiate_theme();
        update_theme_state();persist_settings();break;
    case UiAction::RefreshTheme:case UiAction::PreviewThemeAccent:case UiAction::PreviewThemeField:
    case UiAction::PreviewThemePreset:case UiAction::SaveConsoleTheme:case UiAction::CancelConsoleTheme:
    case UiAction::RestoreConsoleTheme:change_theme(r);break;
    case UiAction::ReadParameter:
        watched_parameter_=platform::WideToUtf8(r.argument);
        if(watched_parameter_.empty())publish([](UiState& s){s.parameter.reset();});
        else {read_parameter(watched_parameter_);next_parameter_poll_=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);}
        break;
    case UiAction::SetParameter:change_parameter(r);break;
    case UiAction::SetGuestMode: {
        const bool enabled=r.argument==L"1";
        if(enabled==settings_.guest_mode)break;
        // Changing authorization retires the transport session as well as its
        // privileged observations. Neither direction auto-selects a device.
        manual_disconnect_=true;selected_path_.clear();
        device_.disconnect();gateway_.disconnect();device_.clear_key();reset_theme_session();settings_.guest_mode=enabled;
        publish([&](UiState& s){ClearDeviceSnapshot(s);s.connection=UiConnection::Disconnected;
            s.selected_device.clear();s.key_imported=false;s.guest_mode=enabled;});
        if(!enabled&&!offline_) {
            platform::AdminKey key;std::wstring error;
            if(platform::LoadAdminKey(key,error))device_.set_key(key.bytes());
            else if(!error.empty())record(UiSeverity::Warning,text(L"Owner key",L"Ключ владельца"),error);
            publish([&](UiState& s){s.key_imported=device_.has_key();});
        }
        localize_dependencies();persist_settings();
        record(UiSeverity::Info,enabled?text(L"Guest mode enabled",L"Гостевой режим включён"):
            text(L"Guest mode disabled",L"Гостевой режим выключен"),
            text(L"Select a device explicitly to start a new session.",L"Выберите устройство вручную для нового подключения."));
        break;
    }
    case UiAction::ConnectWifi:record(UiSeverity::Warning,L"Wi-Fi",snapshot().wifi_note);break;
    case UiAction::SetWifiEndpoint:publish([&](UiState& s){s.wifi_endpoint=r.argument;});break;
    case UiAction::RefreshBootProfiles:case UiAction::SelectBootProfile:record(UiSeverity::Info,text(L"Boot profiles",L"Профили загрузки"),snapshot().boot_note);break;
    case UiAction::RefreshFiles:case UiAction::DownloadFile:case UiAction::UploadFile:case UiAction::DeleteFile:
        record(UiSeverity::Info,text(L"Files",L"Файлы"),snapshot().files_note);break;
    case UiAction::RefreshModules:case UiAction::InstallModule:case UiAction::RemoveModule:
        record(UiSeverity::Info,text(L"Modules",L"Модули"),snapshot().modules_note);break;
    case UiAction::Quit:break;
    }
}
}
