"""Linux WLAN adapter using NetworkManager over the existing kernel driver.

No device discovery, elevated privilege, credentials, or connection changes.
Use only on an explicitly selected cooperative Linux backend. Tests inject
a runner and never access a real radio. No browser endpoint.
"""
from dataclasses import dataclass
import os
import re
import subprocess
import sys

MAX_OUTPUT=256*1024
MAX_APS=512
MAC=re.compile(r"(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}")
IFNAME=re.compile(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,14}")

class WlanError(RuntimeError):pass

@dataclass(frozen=True)
class AccessPoint:
    ssid:str
    bssid:str
    frequency_mhz:int
    signal_percent:int
    security:str
    active:bool

def split_terse(line):
    fields=[];part=[];escaped=False
    for char in line:
        if escaped:
            if char not in (":","\\"):raise WlanError("invalid nmcli escape")
            part.append(char);escaped=False
        elif char=="\\":escaped=True
        elif char==":":fields.append("".join(part));part=[]
        else:part.append(char)
    if escaped:raise WlanError("truncated nmcli escape")
    fields.append("".join(part))
    return fields

def parse_access_points(output):
    if not isinstance(output,str) or len(output.encode("utf-8"))>MAX_OUTPUT:
        raise WlanError("invalid scan output size")
    result=[];seen=set();active_count=0
    for line in output.splitlines():
        if not line:continue
        fields=split_terse(line)
        if len(fields)!=6:raise WlanError("invalid scan record")
        active,bssid,ssid,freq,signal,security=fields
        m=re.fullmatch(r"([0-9]{4,5})(?: MHz)?",freq)
        if (active not in ("","*"," ") or not MAC.fullmatch(bssid) or not m
                or not re.fullmatch(r"[0-9]{1,3}",signal)
                or len(ssid.encode("utf-8"))>128 or len(security)>128):
            raise WlanError("invalid access point fields")
        frequency=int(m[1]);strength=int(signal)
        if not 2300<=frequency<=7125 or not 0<=strength<=100:
            raise WlanError("invalid radio telemetry")
        bssid=bssid.lower()
        if bssid in seen or len(result)>=MAX_APS:raise WlanError("duplicate or excessive scan records")
        seen.add(bssid);active_count+=active=="*"
        if active_count>1:raise WlanError("ambiguous active association")
        result.append(AccessPoint(ssid,bssid,frequency,strength,security,active=="*"))
    return tuple(result)

def run_nmcli(args):
    if sys.platform!="linux":raise WlanError("Linux backend only")
    try:
        completed=subprocess.run(["/usr/bin/nmcli","--wait","10",*args],
            stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE,
            env={**os.environ,"LC_ALL":"C","LANG":"C"},timeout=12,check=False)
    except (OSError,subprocess.TimeoutExpired) as exc:
        raise WlanError("NetworkManager unavailable or timed out") from exc
    if completed.returncode:raise WlanError("NetworkManager request failed")
    if len(completed.stdout)>MAX_OUTPUT:raise WlanError("NetworkManager output too large")
    try:return completed.stdout.decode("utf-8")
    except UnicodeDecodeError as exc:raise WlanError("invalid NetworkManager text") from exc

class LinuxWlan:
    def __init__(self,interface,runner=run_nmcli):
        if not isinstance(interface,str) or not IFNAME.fullmatch(interface):
            raise ValueError("explicit Linux interface name required")
        self.interface=interface;self.runner=runner
    def scan(self,*,refresh=False):
        if type(refresh) is not bool:raise ValueError("refresh must be boolean")
        output=self.runner(["--terse","--escape","yes","--fields",
            "IN-USE,BSSID,SSID,FREQ,SIGNAL,SECURITY","device","wifi","list",
            "ifname",self.interface,"--rescan","yes" if refresh else "no"])
        return parse_access_points(output)
    def status(self):
        # Cached AP list is not a link reachability probe.
        active=next((ap for ap in self.scan() if ap.active),None)
        return {"interface":self.interface,"associated":active is not None,
                "access_point":active}
