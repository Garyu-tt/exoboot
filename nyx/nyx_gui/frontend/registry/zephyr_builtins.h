/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_BUILTINS_H
#define EXO_ZEPHYR_BUILTINS_H
#include "zephyr_shell.h"
#include "zephyr_native_caps.h"

/* Native adapters supply the actual actions. The existing capability
 * catalog is retained as a leaf-action catalog, never a sidebar list. */
enum { EXO_ZA_ISO=EXO_ZEPHYR_COUNT, EXO_ZA_DISKS, EXO_ZA_NONE };
#define ZLEAF(name,id) {name,id}
#define ZFOLDER(name,array) {name,array,sizeof(array)/sizeof((array)[0])}
#define ZEMPTY(name) {name,NULL,0}
static const struct exo_zs_leaf zmedia_overview[]={ZLEAF("Open Virtual Platform",EXO_ZEPHYR_MEDIA)};
static const struct exo_zs_leaf zmedia_disks[]={ZLEAF("Inspect virtual disks",EXO_ZA_DISKS)};
static const struct exo_zs_leaf zmedia_iso[]={ZLEAF("Inspect ISO images",EXO_ZA_ISO)};
static const struct exo_zs_leaf zmedia_usb[]={ZLEAF("Guest USB hotplug (not ready)",EXO_ZA_NONE)};
static const struct exo_zs_leaf znet_overview[]={ZLEAF("Open connectivity tools",EXO_ZEPHYR_CONNECTIVITY)};
static const struct exo_zs_leaf znet_wifi[]={ZLEAF("Wi-Fi profiles / cached networks",EXO_ZEPHYR_CONNECTIVITY)};
static const struct exo_zs_leaf znet_usb[]={ZLEAF("USB tools",EXO_ZEPHYR_CONNECTIVITY)};
static const struct exo_zs_leaf znet_bt[]={ZLEAF("Bluetooth / controllers",EXO_ZEPHYR_BLUETOOTH)};
static const struct exo_zs_leaf znet_eth[]={ZLEAF("Ethernet",EXO_ZEPHYR_ETHERNET)};
static const struct exo_zs_leaf zmeapi[]={ZLEAF("Open native MEAPI tools",EXO_ZEPHYR_MEAPI)};
static const struct exo_zs_leaf zmeapi_remote[]={ZLEAF("Remote runtime status (not verified)",EXO_ZA_NONE)};
static const struct exo_zs_leaf zasm[]={ZLEAF("ASMODEUS provider not integrated",EXO_ZEPHYR_ASMODEUS)};
static const struct exo_zs_leaf zsys_hw[]={ZLEAF("Hardware information",EXO_ZEPHYR_HARDWARE)};
static const struct exo_zs_leaf zsys_diag[]={ZLEAF("Diagnostics",EXO_ZEPHYR_DIAGNOSTICS)};
static const struct exo_zs_leaf zsys_av[]={ZLEAF("Display",EXO_ZEPHYR_DISPLAY),ZLEAF("Audio",EXO_ZEPHYR_AUDIO)};
static const struct exo_zs_leaf zsys_power[]={ZLEAF("Power menu",EXO_ZEPHYR_POWER)};
static const struct exo_zs_leaf zsys_settings[]={ZLEAF("System settings",EXO_ZEPHYR_SETTINGS)};
static const struct exo_zs_module zmedia={"virtual-media","Virtual Media",{
    ZFOLDER("Overview",zmedia_overview),ZFOLDER("Disks",zmedia_disks),
    ZFOLDER("USB",zmedia_usb),ZFOLDER("ISO",zmedia_iso),ZEMPTY("Settings")}};
static const struct exo_zs_module zconnect={"connectivity","Connectivity",{
    ZFOLDER("Overview",znet_overview),ZFOLDER("Wi-Fi",znet_wifi),
    ZFOLDER("USB",znet_usb),ZFOLDER("Bluetooth",znet_bt),ZFOLDER("Ethernet",znet_eth)}};
static const struct exo_zs_module zmanagement={"meapi","MEAPI",{
    ZFOLDER("Overview",zmeapi),ZFOLDER("Network",zmeapi_remote),
    ZEMPTY("Devices"),ZEMPTY("Sessions"),ZFOLDER("Settings",zmeapi)}};
static const struct exo_zs_module zperformance={"asmodeus","ASMODEUS",{
    ZFOLDER("Overview",zasm),ZEMPTY("CPU / GPU"),ZEMPTY("Memory"),
    ZEMPTY("Cooling"),ZEMPTY("Profiles")}};
static const struct exo_zs_module zsystem={"system","System",{
    ZFOLDER("Hardware",zsys_hw),ZFOLDER("Diagnostics",zsys_diag),
    ZFOLDER("Display / Audio",zsys_av),ZFOLDER("Power",zsys_power),
    ZFOLDER("Settings",zsys_settings)}};
#undef ZLEAF
#undef ZFOLDER
#undef ZEMPTY
static inline int exo_zs_register_native(struct exo_zs_registry *r)
{
    static const struct exo_zs_module *const providers[]={
        &zmedia,&zconnect,&zmanagement,&zperformance,&zsystem};
    for(unsigned i=0;i<sizeof providers/sizeof providers[0];++i)
        if(exo_zs_register(r,providers[i]))return -1;
    return 0;
}
#endif
