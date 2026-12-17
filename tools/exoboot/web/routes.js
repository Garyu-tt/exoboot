/* Generated presentation metadata; no command implementation. */
window.ExobootRoutes = {
  "schema": "exoboot.presentation.routes/1",
  "source": "nyx/nyx_gui/frontend/registry/root_routes.h",
  "roots": [
    {
      "id": "EXO_ROOT_HOME",
      "numericId": 12,
      "route": "exoboot/home",
      "name": "Home",
      "description": "Read-only system dashboard",
      "icon": "home",
      "children": [],
      "ru": "Главная"
    },
    {
      "id": "EXO_ROOT_BOOT",
      "numericId": 13,
      "route": "exoboot/boot",
      "name": "Boot",
      "description": "Boot sources and execution profiles",
      "icon": "boot",
      "children": [
        {
          "id": "EXO_PAGE_BOOT",
          "route": "exoboot/boot/boot",
          "name": "Boot Manager",
          "description": "Configured systems and payloads",
          "details": {
            "en": "Only advertised profiles are available. Starting a selected profile requires its explicit action and provider support.",
            "ru": "Доступны только объявленные консолью профили. Запуск требует отдельного действия и поддержки поставщика."
          },
          "ru": "Менеджер загрузки",
          "ruDescription": "Системы и загрузочные профили",
          "icon": "boot-manager",
          "webView": "unavailable",
          "availability": "requires-boot-provider"
        },
        {
          "id": "EXO_PAGE_VIRTUAL",
          "route": "exoboot/boot/virtual",
          "name": "Virtual Platform",
          "description": "Image/disk inspection and emuMMC; guest execution/USB unavailable",
          "details": {
            "en": "Virtual media and guest execution require an actual provider. This row does not enable an unavailable capability.",
            "ru": "Виртуальные носители и запуск гостевой среды требуют реального поставщика. Наличие строки не включает функцию."
          },
          "ru": "Виртуальная платформа",
          "ruDescription": "Образы, устройства и среда исполнения",
          "icon": "virtual",
          "webView": "unavailable",
          "availability": "requires-virtual-media-provider"
        }
      ],
      "ru": "Загрузка"
    },
    {
      "id": "EXO_ROOT_DEVICE",
      "numericId": 14,
      "route": "exoboot/device",
      "name": "Device",
      "description": "Hardware, storage and diagnostics",
      "icon": "device",
      "children": [
        {
          "id": "EXO_PAGE_HARDWARE",
          "route": "exoboot/device/hardware",
          "name": "Hardware",
          "description": "SoC, memory and hardware information",
          "details": {
            "en": "Read received hardware observations. A missing or stale value is not interpreted as zero.",
            "ru": "Полученные сведения об оборудовании. Отсутствующее или устаревшее значение не считается нулём."
          },
          "ru": "Оборудование",
          "ruDescription": "Процессор, память и телеметрия",
          "icon": "hardware",
          "webView": "telemetry",
          "availability": "cached-telemetry"
        },
        {
          "id": "EXO_PAGE_TOOLS",
          "route": "exoboot/device/tools",
          "name": "Storage",
          "description": "SD, eMMC and emuMMC tools",
          "details": {
            "en": "Browse files through the supported storage interface. File changes require explicit actions and current permissions.",
            "ru": "Файлы доступны через штатный интерфейс накопителя. Изменения требуют отдельного действия и текущих разрешений."
          },
          "ru": "Накопители",
          "ruDescription": "SD-карта, eMMC и emuMMC",
          "icon": "storage",
          "webView": "unavailable",
          "availability": "requires-storage-provider"
        },
        {
          "id": "EXO_PAGE_DIAGNOSTICS",
          "route": "exoboot/device/diagnostics",
          "name": "Diagnostics",
          "description": "System tests and diagnostic export",
          "details": {
            "en": "Inspect real samples and operation logs, or export a report. Empty graphs mean measurements have not arrived.",
            "ru": "Реальные измерения, журналы и экспорт отчёта. Пустой график означает отсутствие полученных данных."
          },
          "ru": "Диагностика",
          "ruDescription": "Измерения, история и экспорт",
          "icon": "diagnostics",
          "webView": "telemetry",
          "availability": "cached-telemetry"
        },
        {
          "id": "EXO_PAGE_POWER",
          "route": "exoboot/device/power",
          "name": "Power",
          "description": "Restart and shutdown controls",
          "details": {
            "en": "Power operations require a provider and explicit confirmation. Inspecting this row performs no operation.",
            "ru": "Операции питания требуют поставщика и явного подтверждения. Просмотр строки ничего не выполняет."
          },
          "ru": "Питание",
          "ruDescription": "Перезапуск и выключение с подтверждением",
          "icon": "power",
          "webView": "power",
          "availability": "gateway-capabilities"
        }
      ],
      "ru": "Устройство"
    },
    {
      "id": "EXO_ROOT_CONNECTIONS",
      "numericId": 15,
      "route": "exoboot/connections",
      "name": "Connections",
      "description": "Local and remote interfaces",
      "icon": "connections",
      "children": [
        {
          "id": "EXO_PAGE_USB",
          "route": "exoboot/connections/usb",
          "name": "Connectivity",
          "description": "USB and wireless configuration",
          "details": {
            "en": "Inspect the available connection providers. Each environment retains its supported connection and authentication flow.",
            "ru": "Доступные поставщики подключений. Каждая среда сохраняет поддерживаемый порядок соединения и авторизации.",
            "surfaces": {
              "companion": {
                "en": "Choose a detected device, then connect explicitly. Offline mode opens no transport; Guest uses public status only.",
                "ru": "Выберите найденное устройство и подключитесь. Офлайн-режим не открывает транспорт; гостю доступно публичное состояние."
              }
            }
          },
          "ru": "Интерфейсы",
          "ruDescription": "USB и беспроводные подключения",
          "icon": "usb",
          "webView": "session",
          "availability": "status-observer"
        },
        {
          "id": "EXO_PAGE_MANAGEMENT",
          "route": "exoboot/connections/management",
          "name": "Remote Management",
          "description": "MEAPI and IPMI configuration",
          "details": {
            "en": "Use the existing IPMI gateway and supported queries. Direct USB and the gateway cannot independently own one console session.",
            "ru": "Штатный шлюз IPMI и поддерживаемые запросы. Прямой USB и шлюз не могут независимо владеть одним сеансом."
          },
          "ru": "Удалённое управление",
          "ruDescription": "Встроенная консоль IPMI и ввод",
          "icon": "ipmi",
          "webView": "remote",
          "availability": "gateway-capabilities"
        }
      ],
      "ru": "Подключения"
    },
    {
      "id": "EXO_ROOT_SETTINGS",
      "numericId": 16,
      "route": "exoboot/settings",
      "name": "Settings",
      "description": "Configuration, security and service",
      "icon": "settings",
      "children": [
        {
          "id": "EXO_PAGE_SETUP",
          "route": "exoboot/settings/setup",
          "name": "System Setup",
          "description": "Boot and interface configuration",
          "details": {
            "en": "Local appearance and console-owned settings are separate. Console edits use the version actually displayed.",
            "ru": "Оформление ПК отделено от настроек консоли. Изменения консоли учитывают показанную версию."
          },
          "ru": "Система",
          "ruDescription": "Оформление и настройки интерфейса",
          "icon": "setup",
          "webView": "settings",
          "availability": "local-presentation"
        },
        {
          "id": "EXO_PAGE_SECURITY",
          "route": "exoboot/settings/security",
          "name": "Security",
          "description": "Security settings and policies",
          "details": {
            "en": "Inspect supported access policies and trust state. Enrollment and credential operations require an advertised provider.",
            "ru": "Поддерживаемые правила доступа и состояние доверия. Сопряжение и работа с ключами требуют объявленного поставщика.",
            "surfaces": {
              "companion": {
                "en": "Manage the owner key through the authorized interface. Guest never loads, imports or removes owner credentials.",
                "ru": "Управление ключом через разрешённый интерфейс. Гостевой режим не загружает, не импортирует и не удаляет ключ владельца."
              }
            }
          },
          "ru": "Безопасность",
          "ruDescription": "Разрешения и доверенные подключения",
          "icon": "security",
          "webView": "security",
          "availability": "requires-pairing-provider"
        },
        {
          "id": "EXO_PAGE_MAINTENANCE",
          "route": "exoboot/settings/maintenance",
          "name": "Maintenance",
          "description": "Firmware reload and service tools",
          "details": {
            "en": "Inspect maintenance operations available in this environment. Installation and recovery require their supported provider and explicit user action.",
            "ru": "Операции обслуживания этой среды. Установка и восстановление требуют штатного поставщика и явного действия пользователя.",
            "surfaces": {
              "companion": {
                "en": "Validate an archive before explicit installation. Manual recovery consent does not guarantee automatic rollback.",
                "ru": "Сначала проверка архива, затем явная установка. Согласие на ручное восстановление не гарантирует автоматический откат."
              }
            }
          },
          "ru": "Обслуживание",
          "ruDescription": "Обновления и восстановление",
          "icon": "maintenance",
          "webView": "unavailable",
          "availability": "requires-desktop-updater"
        },
        {
          "id": "EXO_PAGE_ABOUT",
          "route": "exoboot/settings/about",
          "name": "About",
          "description": "System overview and credits",
          "details": {
            "en": "View actual application and firmware versions and project information.",
            "ru": "Версии приложения и прошивки, полученные сведения о проекте."
          },
          "ru": "О платформе",
          "ruDescription": "Версия и сведения о проекте",
          "icon": "about",
          "webView": "about",
          "availability": "local-presentation"
        }
      ],
      "ru": "Настройки"
    }
  ]
};
