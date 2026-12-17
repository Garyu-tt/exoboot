/* SPDX-License-Identifier: GPL-2.0-only */
#include "setup_catalog.h"
#include "catalog.h"

const char *const exui_setup_home_choices[4]={"Main menu","All Configs","Main entries","Additional entries"};
const char *const exui_setup_density_choices[2]={"8","10"};
const char *const exui_setup_verify_choices[4]={"Off","Sparse","Full","Full (Hashes)"};

#define TYPE_SETUP_ACTION EXUI_ACTION
#define TYPE_SETUP_BOOL EXUI_BOOL
#define TYPE_SETUP_UINT EXUI_INT
#define TYPE_SETUP_CHOICE EXUI_ENUM
#define CONTROL_SETUP_ACTION EXUI_COMMAND
#define CONTROL_SETUP_BOOL EXUI_TOGGLE
#define CONTROL_SETUP_UINT EXUI_SLIDER
#define CONTROL_SETUP_CHOICE EXUI_CHOICE
#define LOCAL_SETUP_ACTION EXUI_PERM_LOCAL
#define LOCAL_SETUP_BOOL 0u
#define LOCAL_SETUP_UINT 0u
#define LOCAL_SETUP_CHOICE 0u
#define CHOICES_SET_HOME exui_setup_home_choices
#define CHOICES_SET_DENSITY exui_setup_density_choices
#define CHOICES_SET_VERIFY exui_setup_verify_choices
#define CHOICES_SET_AUTOBOOT NULL
#define CHOICES_SET_DELAY NULL
#define CHOICES_SET_NOGC NULL
#define CHOICES_SET_R2P NULL
#define CHOICES_SET_POWER NULL
#define CHOICES_SET_BACKLIGHT NULL
#define CHOICES_SET_THEME NULL
#define CHOICES_SET_CLOCK NULL
#define CHOICES_SET_JOYCON_EXPORT NULL
#define CHOICES_SET_INTERFACE_SAVE NULL
#define CHOICES_SET_BEHAVIOR_SAVE NULL
#define COUNT_SETUP_ACTION(max) 0u
#define COUNT_SETUP_BOOL(max) 0u
#define COUNT_SETUP_UINT(max) 0u
#define COUNT_SETUP_CHOICE(max) ((max)+1u)
#define STEP_SETUP_ACTION(step) (step)
#define STEP_SETUP_BOOL(step) (step)
/* The original +/- step is a UI increment. LVGL's sliders accept every
 * integer in range, so it must not reject a valid current hardware value. */
#define STEP_SETUP_UINT(step) 1u
#define STEP_SETUP_CHOICE(step) (step)

static const exui_feature features[]={
#define EXUI_SETUP(index,id,en,ru,help,section,row,kind,risk,value,min,max,step,action) \
 {id,"exoboot.setup",TYPE_##kind,EXUI_CONFIG,{min,max,STEP_##kind(step),CHOICES_##index,COUNT_##kind(max),0}, \
 EXUI_ENV_ALL,0,EXUI_PERM_READ,EXUI_PERM_CONFIGURE|EXUI_PERM_OWNER|LOCAL_##kind,0,1, \
 {en,ru,help,help,CONTROL_##kind,4,""}},
#include "setup_catalog.inc"
#undef EXUI_SETUP
};

#define ROOT "exoboot/system/preferences"
#define PARENT_SETUP_BOOT ROOT "/boot"
#define PARENT_SETUP_POWER ROOT "/power"
#define PARENT_SETUP_INTERFACE ROOT "/interface"
#define PARENT_SETUP_BEHAVIOR ROOT "/behavior"
#define FOLDER(id,parent,en,ru) {id,parent,"exoboot",NULL,NULL,en,ru,4,EXUI_ROUTE_FOLDER,-1,EXUI_VIEW_FOLDER}
static const exui_route routes[]={
    FOLDER(ROOT,"exoboot/system","Preferences","Параметры"),
    FOLDER(PARENT_SETUP_BOOT,ROOT,"Boot Configuration","Настройки загрузки"),
    FOLDER(PARENT_SETUP_POWER,ROOT,"Power Configuration","Настройки питания"),
    FOLDER(PARENT_SETUP_INTERFACE,ROOT,"Display / Input","Экран / ввод"),
    FOLDER(PARENT_SETUP_BEHAVIOR,ROOT,"Startup / Data","Запуск / данные"),
#define EXUI_SETUP(index,id,en,ru,help,section,row,kind,risk,value,min,max,step,action) \
    {ROOT "/" id,PARENT_##section,"exoboot", \
     EXUI_SETUP_##index==EXUI_SETUP_SET_THEME?"exoboot/system/theme":NULL, \
     EXUI_SETUP_##index==EXUI_SETUP_SET_THEME?NULL:id,en,ru,4, \
     EXUI_SETUP_##index==EXUI_SETUP_SET_THEME?EXUI_ROUTE_ALIAS:0,-1,EXUI_VIEW_GENERIC},
#include "setup_catalog.inc"
#undef EXUI_SETUP
};
static const char *const dependencies[]={"exoboot.platform"};
const exui_module exui_setup_catalog={"exoboot.setup",features,sizeof(features)/sizeof(features[0]),
    routes,sizeof(routes)/sizeof(routes[0]),dependencies,1};
exui_result exui_register_setup(exui_registry *registry) { return exui_register(registry,&exui_setup_catalog); }
