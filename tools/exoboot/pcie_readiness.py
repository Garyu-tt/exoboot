#!/usr/bin/env python3
"""Offline comparison of recorded PCIe evidence to B01 board references.

No USB access, register access, authorization or hardware control.
A matching register setting is not a measured voltage or proof of safety.
"""
import argparse
import json
from pathlib import Path

IDENTITIES = {(1,1), (2,2), (2,3), (2,4)}
BOARDS = {1:"Icosa", 2:"Iowa", 3:"Hoag", 4:"Aula"}
MODE_NAMES = ("disabled", "global_low_power", "low_power", "normal")


def uint(data, key, maximum):
    if not isinstance(data, dict):
        raise ValueError("evidence must be an object")
    value = data.get(key)
    if type(value) is not int or not 0 <= value <= maximum:
        raise ValueError("invalid " + key)
    return value


def identity(data):
    chip, board = uint(data,"chip",2), uint(data,"board",4)
    if (chip,board) not in IDENTITIES:
        raise ValueError("unsupported board/chip")
    return chip,board,uint(data,"flags",255)


def report(resource, supply=None):
    chip,board,flags = identity(resource)
    for k in ("clamp_raw","plle_base","plle_misc","plle_aux"):
        uint(resource,k,0xfffffffe)
    if uint(resource,"decoded",1) != int(chip==1):
        raise ValueError("invalid PLLE decode flag")
    # Stable raw fields do not establish isolation or clock delivery.
    missing = ["electrical_isolation_unverified", "reference_clock_unverified",
               "shared_resource_ownership_unverified", "recovery_unverified"]
    observed = []
    for mask,name in ((64,"padctl_reset_asserted"),(128,"uphy_reset_asserted"),
                      (8,"pcie_reset_asserted"),(16,"afi_reset_asserted"),
                      (32,"pciex_reset_asserted")):
        if flags & mask: observed.append(name)
    for mask,name in ((1,"power_domain_off"),(2,"pcie_clock_off"),(4,"afi_clock_off")):
        if not flags & mask: observed.append(name)
    result = dict(board=BOARDS[board], chip=chip, flags=flags,
                  resource_observations=observed, unverified=missing,
                  supplies=None, authorization="none",
                  link_state="not_observed")
    if chip!=2:
        if supply is not None: raise ValueError("supply format is B01 only")
        missing.append("B01_supply_format_not_applicable")
        return result
    if supply is None:
        missing.append("supply_sample_missing")
        return result
    if identity(supply)!=(chip,board,flags):
        raise ValueError("resource and supply observations disagree")
    sd3,sd_cfg,status,ldo,ldo_cfg=(uint(supply,k,255) for k in
        ("sd3","sd3_cfg","statsd","ldo1","ldo1_cfg2"))
    # Selector calculations use existing BDK steps. Compare with the
    # pinned Switchroot B01 DTS, not the generic BDK default.
    rails = {}
    for name,uv,expected,maximum,mode,pok in (
        ("sd3",600000+12500*sd3,1800000,1800000,(sd_cfg>>4)&3,not(status&16)),
        ("ldo1",800000+25000*(ldo&63),1000000,1050000,(ldo>>6)&3,bool(ldo_cfg&8))):
        rails[name]=dict(selector_uv=uv if uv<=maximum else None, reference_uv=expected,
                         selector_within_bdk_range=uv<=maximum,
                         selector_matches_reference=uv==expected,
                         configured_mode=MODE_NAMES[mode], power_ok_bit=pok,
                         measured_voltage_uv=None, physical_enabled=None)
        if uv>maximum: observed.append(name+"_selector_outside_bdk_range")
        if uv!=expected: observed.append(name+"_selector_differs_from_reference")
        if mode!=3: observed.append(name+"_mode_not_normal")
        if not pok: observed.append(name+"_power_ok_not_reported")
    result["supplies"]=rails
    missing.append("fps_control_source_unverified")
    missing.append("physical_rail_voltage_unmeasured")
    missing.append("cross_sample_atomicity_unverified")
    return result


def fps_report(data):
    chip,board,flags=identity(data)
    if chip!=2:raise ValueError("FPS format is B01 only")
    cfg=[uint(data,k,255) for k in ("cfg0","cfg1","cfg2")]
    rails={}
    for name in ("sd3","ldo1"):
        raw=uint(data,name,255)
        src=raw>>6
        rails[name]=dict(raw=raw,source=src,control="direct_mode" if src==3 else "fps",
                         power_up_slot=(raw>>3)&7,power_down_slot=raw&7,
                         sequencer_config=None if src==3 else cfg[src],
                         physical_enabled=None)
    return dict(chip=chip,board=board,flags=flags,rails=rails,
                sequencer_config=cfg,authorization="none")


def preparation_obstacles(resource, supply, clock, fps):
    """B01 register prerequisites, not permission or electrical evidence."""
    chip,board,flags=identity(resource)
    if chip!=2 or any(identity(x)!=(chip,board,flags) for x in (supply,clock,fps)):
        raise ValueError("inconsistent UPHY preparation evidence")
    rails=fps_report(fps)["rails"]
    sd3,sd_cfg,status,ldo,ldo_cfg=(uint(supply,k,255) for k in
        ("sd3","sd3_cfg","statsd","ldo1","ldo1_cfg2"))
    raw=uint(clock,"raw",0xfffffffe)
    checks=(
        (sd3!=96,"sd3_selector"),
        (bool(status&16),"sd3_power_ok"),
        ((ldo&63)!=8,"ldo1_selector"),
        (rails["ldo1"]["source"]==3 and ldo>>6!=3,"ldo1_mode"),
        (not(ldo_cfg&8),"ldo1_power_ok"),
        (not(raw&256),"management_clock_gate"),
        (bool(flags&192),"shared_reset"),
        ((flags&63)!=63,"private_controller"),
        (rails["ldo1"]["source"]!=3,"ldo1_fps_control"),
        (rails["sd3"]["source"]==3 and (sd_cfg&48)!=48,"sd3_mode"))
    return dict(obstacles=[name for blocked,name in checks if blocked],
                obstacle_mask=sum(1<<i for i,(blocked,_) in enumerate(checks) if blocked),
                register_prerequisites_met=not any(blocked for blocked,_ in checks),
                authorization="none")


def full_report(resource, supply, clock, fps=None):
    result = report(resource, supply)
    chip,board,flags = identity(resource)
    result["fps"]=None
    result["preparation"]=None
    if chip==2 and supply is not None and clock is not None and fps is not None:
        result["preparation"]=preparation_obstacles(resource,supply,clock,fps)
    if fps is not None:
        if identity(fps)!=(chip,board,flags):raise ValueError("resource and FPS observations disagree")
        decoded=fps_report(fps)
        result["fps"]=decoded
        if result["supplies"] is not None:
            result["unverified"].remove("fps_control_source_unverified")
            for name,rail in decoded["rails"].items():
                supply_rail=result["supplies"][name]
                supply_rail["control"]=rail["control"]
                supply_rail["fps_source"]=rail["source"]
                if rail["control"]=="fps":
                    # Direct mode bits do not determine sequencer-controlled rails.
                    old=name+"_mode_not_normal"
                    if old in result["resource_observations"]:
                        result["resource_observations"].remove(old)
                    result["resource_observations"].append(name+"_fps_controlled")
    if chip!=2:
        if clock is not None: raise ValueError("clock format is B01 only")
        result["management_clock"]=None
        return result
    if clock is None:
        result["unverified"].append("management_clock_sample_missing")
        result["management_clock"]=None
        return result
    if identity(clock)!=(chip,board,flags):
        raise ValueError("resource and clock observations disagree")
    raw=uint(clock,"raw",0xfffffffe)
    gate=bool(raw&256)
    if not gate: result["resource_observations"].append("management_clock_gate_off")
    result["management_clock"]=dict(raw=raw,gate_enabled=gate,divider_raw=raw&255,
                                     physical_frequency_hz=None)
    result["unverified"].append("management_clock_frequency_unmeasured")
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("resource",type=Path)
    parser.add_argument("--supplies",type=Path)
    args=parser.parse_args()
    try:
        r=json.loads(args.resource.read_text(encoding="utf-8"))
        s=json.loads(args.supplies.read_text(encoding="utf-8")) if args.supplies else None
        print(json.dumps(report(r,s),indent=2,sort_keys=True))
    except (OSError,ValueError) as exc:
        parser.exit(2,str(exc)+"\n")


if __name__=="__main__":
    main()
