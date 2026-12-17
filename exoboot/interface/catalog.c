/* SPDX-License-Identifier: GPL-2.0-only
 * Root order and legacy IDs: Exoboot frontend/registry/root_routes.h,
 * branch46b741f4 plus runtime reconciliation b5d8e78 (see SOURCE.json).
 */
#include "catalog.h"
#include "theme.h"

#define FOLDER EXUI_ROUTE_FOLDER
#define SECTION (EXUI_ROUTE_FOLDER|EXUI_ROUTE_SECTION)
#define CONTEXT (EXUI_ROUTE_FOLDER|EXUI_ROUTE_CONTEXT)
#define ROUTE(id,parent,context,en,ru,icon,flags,legacy,view) \
 {id,parent,context,NULL,NULL,en,ru,icon,flags,legacy,view}
#define ALIAS(id,parent,context,target,en,ru,icon,flags) \
 {id,parent,context,target,NULL,en,ru,icon,(uint16_t)(EXUI_ROUTE_ALIAS|flags),-1,EXUI_VIEW_FOLDER}
static const exui_route routes[]={
 ROUTE("exoboot",NULL,"exoboot","Exoboot","Exoboot",12,CONTEXT,-1,EXUI_VIEW_FOLDER),
 ROUTE("exoboot/home","exoboot","exoboot","Home","Главная",12,SECTION,12,EXUI_VIEW_DASHBOARD),
 ROUTE("exoboot/boot","exoboot","exoboot","Boot","Загрузка",13,SECTION,13,EXUI_VIEW_FOLDER),
 ROUTE("exoboot/device","exoboot","exoboot","Device","Устройство",14,SECTION,14,EXUI_VIEW_FOLDER),
 ROUTE("exoboot/connections","exoboot","exoboot","Connections","Подключения",15,SECTION,15,EXUI_VIEW_FOLDER),
 ROUTE("exoboot/settings","exoboot","exoboot","Settings","Настройки",16,SECTION,16,EXUI_VIEW_FOLDER),
 ROUTE("exoboot/boot/profiles","exoboot/boot","exoboot","Boot Manager","Менеджер загрузки",1,0,1,EXUI_VIEW_BOOT),
 ROUTE("exoboot/boot/virtual","exoboot/boot","exoboot","Virtual Platform","Виртуальная платформа",5,0,5,EXUI_VIEW_GENERIC),
 ROUTE("exoboot/device/hardware","exoboot/device","exoboot","Hardware","Оборудование",3,0,3,EXUI_VIEW_DASHBOARD),
 ROUTE("exoboot/device/storage","exoboot/device","exoboot","Storage","Накопители",2,FOLDER,2,EXUI_VIEW_FILES),
 ROUTE("exoboot/device/diagnostics","exoboot/device","exoboot","Diagnostics","Диагностика",9,0,9,EXUI_VIEW_DIAGNOSTICS),
 ROUTE("exoboot/device/power","exoboot/device","exoboot","Power","Питание",11,0,11,EXUI_VIEW_GENERIC),
 ROUTE("exoboot/connections/connectivity","exoboot/connections","exoboot","Connectivity","Соединение",6,FOLDER,6,EXUI_VIEW_CONNECTIONS),
 ROUTE("exoboot/connections/remote","exoboot/connections","exoboot","Remote Management","Удалённое управление",7,FOLDER,7,EXUI_VIEW_MEAPI),
 ROUTE("exoboot/system","exoboot/settings","exoboot","System Setup","Система",4,FOLDER,4,EXUI_VIEW_SETTINGS),
 ROUTE("exoboot/settings/security","exoboot/settings","exoboot","Security","Безопасность",10,0,10,EXUI_VIEW_PAIRING),
 ROUTE("exoboot/settings/maintenance","exoboot/settings","exoboot","Maintenance","Обслуживание",8,FOLDER,8,EXUI_VIEW_UPDATES),
 ROUTE("exoboot/settings/about","exoboot/settings","exoboot","About","О системе",0,0,0,EXUI_VIEW_GENERIC),
 ROUTE("exoboot/connections/connectivity/usb","exoboot/connections/connectivity","exoboot","USB","USB",6,0,-1,EXUI_VIEW_CONNECTIONS),
 ROUTE("exoboot/connections/connectivity/wifi","exoboot/connections/connectivity","exoboot","Wi-Fi","Wi-Fi",6,0,-1,EXUI_VIEW_CONNECTIONS),
 ROUTE("exoboot/connections/remote/meapi","exoboot/connections/remote","exoboot","MEAPI","MEAPI",7,0,-1,EXUI_VIEW_MEAPI),
 ROUTE("exoboot/connections/remote/ipmi","exoboot/connections/remote","exoboot","IPMI / KVM","IPMI / KVM",7,0,-1,EXUI_VIEW_IPMI),
 ROUTE("exoboot/boot/slots","exoboot/boot/profiles","exoboot","A/B slots","Слоты A/B",1,0,-1,EXUI_VIEW_DASHBOARD),
 ROUTE("exoboot/device/storage/files","exoboot/device/storage","exoboot","SD files","Файлы SD",2,0,-1,EXUI_VIEW_FILES),
 ROUTE("exoboot/system/theme","exoboot/system","exoboot","Theme Editor","Редактор темы",4,0,-1,EXUI_VIEW_THEME),
 ALIAS("exoboot/system/zephyr","exoboot/system","exoboot","zephyr","Zephyr","Zephyr",5,0),
 ROUTE("exoboot/system/companion","exoboot/system","exoboot","Companion","Companion",4,0,-1,EXUI_VIEW_SETTINGS),
 ROUTE("exoboot/settings/maintenance/updates","exoboot/settings/maintenance","exoboot","Updates","Обновления",8,0,-1,EXUI_VIEW_UPDATES),
 ROUTE("exoboot/settings/maintenance/modules","exoboot/settings/maintenance","exoboot","Modules","Модули",5,0,-1,EXUI_VIEW_MODULES),
 ROUTE("exoboot/settings/maintenance/notifications","exoboot/settings/maintenance","exoboot","Operations","История операций",0,0,-1,EXUI_VIEW_NOTIFICATIONS),
 ROUTE("zephyr",NULL,"zephyr","Zephyr","Zephyr",5,CONTEXT,-1,EXUI_VIEW_ZEPHYR),
 ROUTE("zephyr/system","zephyr","zephyr","System","Система",3,SECTION,-1,EXUI_VIEW_ZEPHYR),
 ROUTE("zephyr/modules","zephyr","zephyr","Modules","Модули",5,SECTION,-1,EXUI_VIEW_MODULES),
 ROUTE("zephyr/connections","zephyr","zephyr","Connections","Подключения",6,SECTION,-1,EXUI_VIEW_ZEPHYR),
 ALIAS("zephyr/exoboot","zephyr","zephyr","exoboot","Exoboot","Exoboot",12,EXUI_ROUTE_SECTION),
 ROUTE("zephyr/settings","zephyr","zephyr","Settings","Настройки",4,SECTION,-1,EXUI_VIEW_ZEPHYR),
 {"zephyr/system/audio","zephyr/system","zephyr",NULL,"zephyr.audio.volume","Audio","Звук",3,0,-1,EXUI_VIEW_GENERIC},
 {"zephyr/system/status","zephyr/system","zephyr",NULL,"zephyr.runtime.running","Runtime","Системная оболочка",3,0,-1,EXUI_VIEW_ZEPHYR},
 ALIAS("zephyr/settings/theme","zephyr/settings","zephyr","exoboot/system/theme","Theme Editor","Редактор темы",4,0)
};
static const exui_feature features[]={
 {"exoboot.theme.accent","exoboot.theme",EXUI_RGB,EXUI_CONFIG,{0,0xffffff,1,NULL,0,0},EXUI_ENV_ALL,EXUI_CAP_THEME,
    EXUI_PERM_READ,EXUI_PERM_CONFIGURE|EXUI_PERM_OWNER,0,1,
    {"Accent","Акцент","One console-owned theme; preview/save/cancel are versioned operations.","Единая тема консоли; просмотр, сохранение и отмена учитывают версию.",EXUI_ENTRY,4,"RGB"}},
 {"zephyr.audio.volume","zephyr.audio",EXUI_INT,EXUI_CONFIG,{0,100,1,NULL,0,0},EXUI_ENV_ALL,EXUI_CAP_AUDIO,
    EXUI_PERM_READ,EXUI_PERM_CONFIGURE,1,0,
    {"Volume","Громкость","Available through the running operating system's audio provider.","Доступно через поставщик звука запущенной ОС.",EXUI_SLIDER,3,"%"}},
 {"zephyr.runtime.running","zephyr.runtime",EXUI_BOOL,EXUI_SYSTEM_STATE,{0,1,1,NULL,0,0},EXUI_ENV_ALL,0,
    EXUI_PERM_READ,0,0,0,
    {"Runtime available","Оболочка доступна","Provider session observation; never inferred from a menu.","Наблюдение сеанса поставщика; наличие меню не означает запуск ОС.",EXUI_READOUT,3,""}}
};
const exui_module exui_platform_catalog={"exoboot.platform",features,sizeof(features)/sizeof(features[0]),routes,sizeof(routes)/sizeof(routes[0]),NULL,0};
exui_result exui_register_platform(exui_registry *r){return exui_register(r,&exui_platform_catalog);}
