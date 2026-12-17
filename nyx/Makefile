ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

include $(DEVKITARM)/base_rules

################################################################################

NYX_LOAD_ADDR := 0x81000000
NYX_MAGIC := 0x43544347 #"GCTC"
include ./../Versions.inc

################################################################################

TARGET := nyx
BUILDDIR := ./../build/$(TARGET)
OUTPUTDIR := ./../output
SOURCEDIR = nyx_gui
BDKDIR := bdk
BDKINC := -I../$(BDKDIR) -I../exoboot/interface -I../exoboot/core
VPATH = $(dir $(wildcard ./$(SOURCEDIR)/)) $(dir $(wildcard ./$(SOURCEDIR)/*/)) $(dir $(wildcard ./$(SOURCEDIR)/*/*/))
VPATH += $(dir $(wildcard ./$(SOURCEDIR)/*/*/*/)) $(dir $(wildcard ./$(SOURCEDIR)/*/*/*/*/))
VPATH += $(dir $(wildcard ../$(BDKDIR)/)) $(dir $(wildcard ../$(BDKDIR)/*/)) $(dir $(wildcard ../$(BDKDIR)/*/*/)) $(dir $(wildcard ../$(BDKDIR)/*/*/*/))
VPATH += ../design/exoboot-ui-r02/native

# Track compiler flags
TRACK_CFLAGS = $(BUILDDIR)/.cflags
TRACK_LDFLAGS = $(BUILDDIR)/.ldflags

# Main and graphics.
OBJS =  start exception_handlers nyx heap gfx \
		gui gui_info gui_tools gui_options gui_emmc_tools gui_emummc_tools gui_tools_partition_manager \
		fe_emummc_tools fe_emmc_tools exo_modal exo_operation vector_cache zephyr_view

# Identical portable interface core; unique object names avoid VPATH collisions.
OBJS += interface_owner shared_navigation exui_core exui_catalog exui_theme exui_wire exui_setup_catalog exui_zephyr_interface

# Hardware.
OBJS += actmon bpmp ccplex clock di vic i2c irq timer \
		gpio  pinmux pmc se smmu tsec uart \
		fuse kfuse \
		mc sdram minerva ramdisk \
		sdmmc sdmmc_driver emmc sd nx_emmc_bis \
		bm92t36 bq24193 max17050 max7762x max77620-rtc regulator_5v \
		touch joycon tmp451 fan \
		usbd xusbd usb_descriptors usb_gadget_ums usb_gadget_hid usb_gadget_exr \
		hw_init meapi_wlan meapi_pcie meapi_wlan_platform meapi_fullmac meapi_nvram meapi_fw_bundle meapi_fw_manifest meapi_wlan_capture meapi_pcie_config meapi_pcie_afi meapi_pcie_resource meapi_pcie_bdk meapi_pcie_phy meapi_pcie_power meapi_pcie_power_bdk meapi_pcie_handoff

# Utilities.
OBJS += btn dirlist ianos ini util config sprintf

# Horizon.
OBJS += hos pkg1 pkg2

# Libraries.
OBJS += diskio ff ffunicode ffsystem \
		elfload elfreloc_arm blz lz4 \
		lv_group lv_indev lv_obj lv_refr lv_style lv_vdb \
		lv_draw lv_draw_rbasic lv_draw_vbasic lv_draw_arc lv_draw_img \
		lv_draw_label lv_draw_line lv_draw_rect lv_draw_triangle \
		lv_hal_disp lv_hal_indev lv_hal_tick \
		interui_20 interui_30 ubuntu_mono hekate_symbol_20 hekate_symbol_30 hekate_symbol_120 lv_font_builtin \
		lv_anim lv_area lv_circ lv_color lv_font lv_ll lv_math lv_mem lv_task lv_txt lv_gc \
		lv_bar lv_btn lv_btnm lv_cb lv_cont lv_ddlist lv_img lv_label lv_line lv_list lv_lmeter lv_mbox \
		lv_page lv_roller lv_slider lv_sw lv_tabview lv_ta lv_win lv_log lv_imgbtn \
		lv_theme lv_theme_hekate

ifeq ($(EXO_R228_PROFILE14_CACHE_MMU),1)
OBJS += meapi_linux_direct14_assets
else ifeq ($(EXO_R228_PROFILE14_LAB),1)
OBJS += meapi_linux_direct14_assets
else ifeq ($(EXO_R228_PROFILE14_DIAGNOSTIC),1)
OBJS += meapi_linux_direct14_assets
endif

OBJS := $(addsuffix .o, $(OBJS))
OBJS := $(addprefix $(BUILDDIR)/, $(OBJS))

GFX_INC   := '"../nyx/$(SOURCEDIR)/gfx/gfx.h"'
FFCFG_INC := '"../nyx/$(SOURCEDIR)/libs/fatfs/ffconf.h"'

################################################################################

CUSTOMDEFINES := -DNYX_LOAD_ADDR=$(NYX_LOAD_ADDR) -DNYX_MAGIC=$(NYX_MAGIC)
CUSTOMDEFINES += -DNYX_VER_MJ=$(NYXVERSION_MAJOR) -DNYX_VER_MN=$(NYXVERSION_MINOR) -DNYX_VER_HF=$(NYXVERSION_HOTFX) -DNYX_VER_RL=$(NYXVERSION_REL)

# BDK defines.
CUSTOMDEFINES += -DBDK_MINERVA_CFG_FROM_RAM -DBDK_HW_EXTRA_DEINIT -DBDK_SDMMC_EXTRA_PRINT -DEXO_PCIE_POWER_BDK
# Read-only LD16 inventory has no CPU launch or storage operations.
ifeq ($(EXO_LD16_INVENTORY),1)
ifneq ($(EXO_AB_TRIAL_HOLD),1)
$(error EXO_LD16_INVENTORY requires EXO_AB_TRIAL_HOLD=1)
endif
ifneq ($(filter 1,$(EXO_R228_PROFILE7_LAB) $(EXO_R228_PROFILE14_LAB) $(EXO_R228_PROFILE14_DIAGNOSTIC) $(EXO_R228_PROFILE14_CACHE_MMU) $(EXO_MEAPI_WDT_EXPERIMENTAL) $(EXO_ACTMON_DIAG_EXPERIMENTAL) $(EXO_CCPLEX_CHECKED_POWER)),)
$(error EXO_LD16_INVENTORY cannot share other hardware trials)
endif
CUSTOMDEFINES += -DEXO_LD16_INVENTORY
endif
ifeq ($(EXO_LD16_SD_TRIAL),1)
ifneq ($(EXO_LD16_INVENTORY),1)
$(error EXO_LD16_SD_TRIAL requires the separate LD16 inventory trial)
endif
CUSTOMDEFINES += -DEXO_LD16_SD_TRIAL
endif
ifeq ($(EXO_LD16_SD_INPUTS),1)
ifneq ($(EXO_LD16_SD_TRIAL),1)
$(error EXO_LD16_SD_INPUTS requires EXO_LD16_SD_TRIAL=1)
endif
CUSTOMDEFINES += -DEXO_LD16_SD_INPUTS -DEXO_LD16_RAM_GUARD
endif
ifeq ($(EXO_LD16_WINDOW),1)
ifneq ($(EXO_LD16_SD_INPUTS),1)
$(error EXO_LD16_WINDOW requires EXO_LD16_SD_INPUTS=1)
endif
CUSTOMDEFINES += -DEXO_LD16_WINDOW
endif
ifeq ($(EXO_LD16_HOLD),1)
ifneq ($(EXO_LD16_WINDOW),1)
$(error EXO_LD16_HOLD requires EXO_LD16_WINDOW=1)
endif
CUSTOMDEFINES += -DEXO_LD16_HOLD
endif
ifeq ($(EXO_LD16_RETAIN),1)
ifneq ($(EXO_LD16_HOLD),1)
$(error EXO_LD16_RETAIN requires EXO_LD16_HOLD=1)
endif
CUSTOMDEFINES += -DEXO_LD16_RETAIN
endif
ifeq ($(EXO_LD16_FENCE),1)
ifneq ($(EXO_LD16_RETAIN),1)
$(error EXO_LD16_FENCE requires EXO_LD16_RETAIN=1)
endif
CUSTOMDEFINES += -DEXO_LD16_FENCE
endif
ifeq ($(EXO_LD16_ORIGIN),1)
ifneq ($(EXO_LD16_FENCE),1)
$(error EXO_LD16_ORIGIN requires EXO_LD16_FENCE=1)
endif
CUSTOMDEFINES += -DEXO_LD16_ORIGIN
endif
ifeq ($(EXO_LD16_HANDOFF),1)
ifneq ($(EXO_LD16_ORIGIN),1)
$(error EXO_LD16_HANDOFF requires EXO_LD16_ORIGIN=1)
endif
CUSTOMDEFINES += -DEXO_LD16_HANDOFF
endif
ifeq ($(EXO_LD16_PLATFORM),1)
ifneq ($(EXO_LD16_HANDOFF),1)
$(error EXO_LD16_PLATFORM requires EXO_LD16_HANDOFF=1)
endif
CUSTOMDEFINES += -DEXO_LD16_PLATFORM
endif
ifeq ($(EXO_LD16_BANKS),1)
ifneq ($(EXO_LD16_PLATFORM),1)
$(error EXO_LD16_BANKS requires EXO_LD16_PLATFORM=1)
endif
CUSTOMDEFINES += -DEXO_LD16_BANKS
endif
# Active ACTMON is an unqualified, non-confirming diagnostic image only.
ifeq ($(EXO_ACTMON_DIAG_EXPERIMENTAL),1)
ifneq ($(EXO_AB_TRIAL_HOLD),1)
$(error EXO_ACTMON_DIAG_EXPERIMENTAL requires EXO_AB_TRIAL_HOLD=1)
endif
ifneq ($(filter 1,$(EXO_R228_PROFILE7_LAB) $(EXO_R228_PROFILE14_LAB) $(EXO_R228_PROFILE14_DIAGNOSTIC) $(EXO_R228_PROFILE14_CACHE_MMU) $(EXO_MEAPI_WDT_EXPERIMENTAL)),)
$(error EXO_ACTMON_DIAG_EXPERIMENTAL cannot share other hardware trials)
endif
CUSTOMDEFINES += -DEXO_ACTMON_DIAG_EXPERIMENTAL
endif
# Lab-only candidate. No production code invokes the trial hook.
ifeq ($(EXO_MEAPI_WDT_EXPERIMENTAL),1)
CUSTOMDEFINES += -DEXO_MEAPI_WDT_EXPERIMENTAL
endif
# Lab-only A/B candidate: leave the confirmed slot unchanged until the
# unconfirmed trial exhausts its attempts and rolls back.
ifeq ($(EXO_AB_TRIAL_HOLD),1)
CUSTOMDEFINES += -DEXO_AB_TRIAL_HOLD
endif
# Lab-only bounded CPU0 ownership adapter. Nothing invokes it unless a
# separately reviewed lab workload is linked in.
ifeq ($(EXO_CCPLEX_CHECKED_POWER),1)
CUSTOMDEFINES += -DEXO_CCPLEX_CHECKED_POWER
endif
# Lab-only bounded R228 profile-7 run.  It is intentionally tied to the
# non-confirming A/B build and kept separate from the unqualified watchdog
# experiment so either recovery mechanism can be evaluated independently.
ifeq ($(EXO_R228_PROFILE7_LAB),1)
ifneq ($(EXO_AB_TRIAL_HOLD),1)
$(error EXO_R228_PROFILE7_LAB requires EXO_AB_TRIAL_HOLD=1)
endif
ifneq ($(EXO_CCPLEX_CHECKED_POWER),1)
$(error EXO_R228_PROFILE7_LAB requires EXO_CCPLEX_CHECKED_POWER=1)
endif
ifeq ($(EXO_MEAPI_WDT_EXPERIMENTAL),1)
$(error EXO_R228_PROFILE7_LAB cannot be combined with EXO_MEAPI_WDT_EXPERIMENTAL)
endif
CUSTOMDEFINES += -DEXO_R228_PROFILE7_LAB -DEXO_BPMP_P0_OBSERVER
endif
# Lab-only authenticated fixed-asset transport and direct-Linux profile14
# checkpoint. Assets, addresses and the ten-minute absolute deadline are fixed
# in the reviewed firmware contract. The image may run only as the
# non-confirming A/B candidate and stays isolated from profile 7 and the
# experimental watchdog path.
ifeq ($(EXO_R228_PROFILE14_LAB),1)
ifneq ($(EXO_AB_TRIAL_HOLD),1)
$(error EXO_R228_PROFILE14_LAB requires EXO_AB_TRIAL_HOLD=1)
endif
ifneq ($(EXO_CCPLEX_CHECKED_POWER),1)
$(error EXO_R228_PROFILE14_LAB requires EXO_CCPLEX_CHECKED_POWER=1)
endif
ifeq ($(EXO_MEAPI_WDT_EXPERIMENTAL),1)
$(error EXO_R228_PROFILE14_LAB cannot be combined with EXO_MEAPI_WDT_EXPERIMENTAL)
endif
ifeq ($(EXO_R228_PROFILE7_LAB),1)
$(error EXO_R228_PROFILE14_LAB cannot be combined with EXO_R228_PROFILE7_LAB)
endif
CUSTOMDEFINES += -DEXO_R228_PROFILE14_LAB -DEXO_BPMP_P0_OBSERVER
endif
# Isolated profile-14 cache/MMU qualification.  It reuses the already checked
# diagnostic fan, thermal and cleanup path, while selecting its own versioned
# runtime contract before the older diagnostic selector.
ifeq ($(EXO_R228_PROFILE14_CACHE_MMU),1)
ifeq ($(EXO_R228_PROFILE14_LAB),1)
$(error EXO_R228_PROFILE14_CACHE_MMU cannot be combined with EXO_R228_PROFILE14_LAB)
endif
ifeq ($(EXO_R228_PROFILE14_DIAGNOSTIC),1)
$(error EXO_R228_PROFILE14_CACHE_MMU cannot be combined with EXO_R228_PROFILE14_DIAGNOSTIC)
endif
ifneq ($(EXO_AB_TRIAL_HOLD),1)
$(error EXO_R228_PROFILE14_CACHE_MMU requires EXO_AB_TRIAL_HOLD=1)
endif
ifneq ($(EXO_CCPLEX_CHECKED_POWER),1)
$(error EXO_R228_PROFILE14_CACHE_MMU requires EXO_CCPLEX_CHECKED_POWER=1)
endif
ifeq ($(EXO_MEAPI_WDT_EXPERIMENTAL),1)
$(error EXO_R228_PROFILE14_CACHE_MMU cannot be combined with EXO_MEAPI_WDT_EXPERIMENTAL)
endif
ifeq ($(EXO_R228_PROFILE7_LAB),1)
$(error EXO_R228_PROFILE14_CACHE_MMU cannot be combined with EXO_R228_PROFILE7_LAB)
endif
CUSTOMDEFINES += -DEXO_R228_PROFILE14_LAB \
	-DEXO_R228_PROFILE14_DIAGNOSTIC \
	-DEXO_R228_PROFILE14_CACHE_MMU -DEXO_BPMP_P0_OBSERVER
endif
# Instrumented profile-14 runtime qualification.  This intentionally selects
# the existing authenticated route while pinning a distinct management
# version and SD asset through EXO_R228_PROFILE14_DIAGNOSTIC.
ifeq ($(EXO_R228_PROFILE14_DIAGNOSTIC),1)
ifeq ($(EXO_R228_PROFILE14_LAB),1)
$(error EXO_R228_PROFILE14_DIAGNOSTIC cannot be combined with EXO_R228_PROFILE14_LAB)
endif
ifneq ($(EXO_AB_TRIAL_HOLD),1)
$(error EXO_R228_PROFILE14_DIAGNOSTIC requires EXO_AB_TRIAL_HOLD=1)
endif
ifneq ($(EXO_CCPLEX_CHECKED_POWER),1)
$(error EXO_R228_PROFILE14_DIAGNOSTIC requires EXO_CCPLEX_CHECKED_POWER=1)
endif
ifeq ($(EXO_MEAPI_WDT_EXPERIMENTAL),1)
$(error EXO_R228_PROFILE14_DIAGNOSTIC cannot be combined with EXO_MEAPI_WDT_EXPERIMENTAL)
endif
ifeq ($(EXO_R228_PROFILE7_LAB),1)
$(error EXO_R228_PROFILE14_DIAGNOSTIC cannot be combined with EXO_R228_PROFILE7_LAB)
endif
CUSTOMDEFINES += -DEXO_R228_PROFILE14_LAB \
	-DEXO_R228_PROFILE14_DIAGNOSTIC -DEXO_BPMP_P0_OBSERVER
endif
# Optional first-B-attempt qualification with confirmed A retained. Omitted
# or exact 0 preserves the original trial-A policy; reject misspelled modes.
ifneq ($(origin EXO_R228_PROFILE14_TRIAL_B),undefined)
ifneq ($(EXO_R228_PROFILE14_TRIAL_B),0)
ifneq ($(EXO_R228_PROFILE14_TRIAL_B),1)
$(error EXO_R228_PROFILE14_TRIAL_B must be 0 or 1)
endif
endif
endif
ifeq ($(EXO_R228_PROFILE14_TRIAL_B),1)
ifeq ($(filter 1,$(EXO_R228_PROFILE14_LAB) $(EXO_R228_PROFILE14_DIAGNOSTIC) $(EXO_R228_PROFILE14_CACHE_MMU)),)
$(error EXO_R228_PROFILE14_TRIAL_B requires a Profile14 lab variant)
endif
ifneq ($(EXO_AB_TRIAL_HOLD),1)
$(error EXO_R228_PROFILE14_TRIAL_B requires EXO_AB_TRIAL_HOLD=1)
endif
ifneq ($(EXO_CCPLEX_CHECKED_POWER),1)
$(error EXO_R228_PROFILE14_TRIAL_B requires EXO_CCPLEX_CHECKED_POWER=1)
endif
CUSTOMDEFINES += -DEXO_R228_PROFILE14_TRIAL_B=1
endif
CUSTOMDEFINES += -DGFX_INC=$(GFX_INC) -DFFCFG_INC=$(FFCFG_INC)

#CUSTOMDEFINES += -DDEBUG

# UART Logging: Max baudrate 12.5M. Disables Joycon on Nyx if UARTB or UARTC.
# DEBUG_UART_PORT - 0: UART_A, 1: UART_B, 2: UART_C.
#CUSTOMDEFINES += -DDEBUG_UART_BAUDRATE=115200 -DDEBUG_UART_INVERT=0 -DDEBUG_UART_PORT=0

# LvGL UART LOG.
#CUSTOMDEFINES += -DDEBUG_UART_LV_LOG

#TODO: Considering reinstating some of these when pointer warnings have been fixed.
WARNINGS := -Wall -Wsign-compare -Wtype-limits -Wno-array-bounds -Wno-stringop-overread -Wno-stringop-overflow
#-fno-delete-null-pointer-checks
#-Wstack-usage=byte-size -fstack-usage

ARCH := -march=armv4t -mtune=arm7tdmi -mthumb-interwork $(WARNINGS)
CFLAGS = $(ARCH) -O2 -g -gdwarf-4 -nostdlib -ffunction-sections -fdata-sections -fomit-frame-pointer -std=gnu11 $(CUSTOMDEFINES)
LDFLAGS = $(ARCH) -nostartfiles -lgcc -Wl,--nmagic,--gc-sections -Xlinker --defsym=NYX_LOAD_ADDR=$(NYX_LOAD_ADDR)
ifeq ($(EXOBOOT_LINK_MAPS),1)
LDFLAGS += -Xlinker -Map -Xlinker $(BUILDDIR)/$(TARGET).map
endif

ifndef NYXECHO
T := $(shell $(MAKE) $(BUILDDIR)/$(TARGET).elf --no-print-directory -nrRf $(firstword $(MAKEFILE_LIST)) NYXECHO="NYXOBJ" | grep -c "NYXOBJ")

N := x
C = $(words $N)$(eval N := x $N)
NYXECHO = echo -ne "\r`expr "  [\`expr $C '*' 100 / $T\`" : '.*\(....\)$$'`%]\033[K"
endif

################################################################################

.PHONY: all clean

all: $(TARGET).bin
	@echo "--------------------------------------"
	@echo -n "Nyx size: "
	$(eval BIN_SIZE = $(shell wc -c < $(OUTPUTDIR)/$(TARGET).bin))
	@echo $(BIN_SIZE)" Bytes"
	@echo "--------------------------------------"

clean:
	@rm -rf $(OBJS)
	@rm -rf $(BUILDDIR)
	@rm -rf $(OUTPUTDIR)

$(TARGET).bin: $(BUILDDIR)/$(TARGET).elf
	@$(OBJCOPY) -S -O binary $< $(OUTPUTDIR)/$@

$(BUILDDIR)/$(TARGET).elf: $(OBJS) $(TRACK_LDFLAGS)
	@echo -ne "\r[100%] Linking $(TARGET).elf\033[K"
	@$(CC) $(LDFLAGS) -T $(SOURCEDIR)/link.ld $(OBJS) -o $@
	@printf "\n$(TARGET) was built with the following flags:\nCFLAGS:  $(CFLAGS)\nLDFLAGS: $(LDFLAGS)\n"

$(BUILDDIR)/exui_%.o: ../exoboot/interface/%.c $(TRACK_CFLAGS) | $(BUILDDIR)
	@$(NYXECHO) Building $@
	@$(CC) $(CFLAGS) $(BDKINC) -MMD -MP -c $< -o $@

$(BUILDDIR)/%.o: %.c $(TRACK_CFLAGS) | $(BUILDDIR)
	@$(NYXECHO) Building $@
	@$(CC) $(CFLAGS) $(BDKINC) -MMD -MP -c $< -o $@

$(BUILDDIR)/%.o: %.S $(TRACK_CFLAGS) | $(BUILDDIR)
	@$(NYXECHO) Building $@
	@$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILDDIR):
	@mkdir -p "$(BUILDDIR)"
	@mkdir -p "$(OUTPUTDIR)"

# Non objects change detectors.
$(TRACK_CFLAGS): $(BUILDDIR)
	@echo '$(CFLAGS)' | cmp -s - $@ || echo '$(CFLAGS)' > $@
$(TRACK_LDFLAGS): $(BUILDDIR)
	@echo '$(LDFLAGS)' | cmp -s - $@ || echo '$(LDFLAGS)' > $@
-include $(OBJS:.o=.d)

# Explicit offline candidate. Reuse the standard objects except GUI, whose
# compile-time label distinguishes a linked client from an available radio.
# The pinned archive is supplied by the builder, never fetched implicitly.
# Do not publish to OUTPUTDIR or convert this ELF into a bootable payload.
WLAN_CANDIDATE := ../build/nyx-wlan-candidate
WLAN_ROOTS := -Wl,-u,we_encode,-u,we_decode,-u,wo_begin,-u,wo_poll,-u,wo_end,-u,wo_ready,-u,wo_status,-u,wo_peak,-u,wst_open,-u,wst_close,-u,wsr_begin,-u,wsr_poll,-u,wsr_end,-u,wpa_sm_set_pmk,-u,wpa_sm_notify_assoc,-u,wpa_sm_rx_eapol,-u,wso_wall_set,-u,os_get_time
.PHONY: wlan-candidate
wlan-candidate: $(OBJS)
	@mkdir -p "$(WLAN_CANDIDATE)"
	@rm -f "$(WLAN_CANDIDATE)/nyx-wlan.tmp.elf" "$(WLAN_CANDIDATE)/nyx-wlan.elf" "$(WLAN_CANDIDATE)/nyx-wlan.map"
	@test -n "$(WLAN_ARCHIVE)" || { echo "WLAN_ARCHIVE must name pinned wpa_supplicant 2.11 archive" >&2; exit 1; }
	@sh ../tools/check_wlan_armv4t.sh "$(WLAN_ARCHIVE)" '' '' "$(WLAN_CANDIDATE)/station.o"
	@$(CC) $(CFLAGS) $(BDKINC) -DEXO_WLAN_CANDIDATE=1 -c $(SOURCEDIR)/frontend/gui.c -o "$(WLAN_CANDIDATE)/gui.o"
	@$(CC) $(LDFLAGS) -T $(SOURCEDIR)/link.ld $(filter-out $(BUILDDIR)/gui.o,$(OBJS)) "$(WLAN_CANDIDATE)/gui.o" "$(WLAN_CANDIDATE)/station.o" $(WLAN_ROOTS) -Wl,-Map,"$(WLAN_CANDIDATE)/nyx-wlan.map" -o "$(WLAN_CANDIDATE)/nyx-wlan.tmp.elf"
	@sh ../tools/check_wlan_candidate.sh "$(WLAN_CANDIDATE)/nyx-wlan.tmp.elf" && mv "$(WLAN_CANDIDATE)/nyx-wlan.tmp.elf" "$(WLAN_CANDIDATE)/nyx-wlan.elf"
