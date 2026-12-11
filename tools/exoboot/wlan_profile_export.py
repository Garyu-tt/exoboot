"""Export public metadata from a reference ProfileStore, never credentials."""
import argparse
from pathlib import Path
from uuid import UUID
from meapi_network_profiles import ProfileStore, SECURITY

def encode(store):
    if len(store.networks)>16:
        raise ValueError("Nyx preview supports at most 16 networks")
    out=bytearray(b"WPF1"+bytes((1,len(store.networks),0,0)))
    for p in store.networks:
        ssid=bytes.fromhex(p.ssid_hex)
        out+=UUID(p.network_id).bytes
        out+=UUID(p.credential_ref).bytes if p.credential_ref else bytes(16)
        out+=ssid.ljust(32,b"\0")
        out+=bytes((len(ssid),SECURITY.index(p.security),p.priority,p.auto_connect))
    return bytes(out)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    data=encode(ProfileStore.load(args.source))
    with args.output.open("xb") as fp:
        fp.write(data)

if __name__=="__main__":
    main()
