"""In-memory initial DHCP address broker for NAT and proxy modes.

No sockets, live DHCP server, packet injection or upstream reservation.
The trusted supervisor must acquire real upstream reservations separately.
Replies are normalized metadata, not packets or proof of network access.
"""
from dataclasses import dataclass
from ipaddress import IPv4Address
from meapi_network_model import Mode
from meapi_guest_nic import GuestNICService
from meapi_address_leases import MAX_LEASE
from meapi_dhcp_bootstrap import decode,DISCOVER,REQUEST,TTL,unicast

@dataclass(frozen=True)
class Offer:
    address:IPv4Address
    server:IPv4Address
    seconds:int
    source:str

class RoutedDhcp:
    def __init__(self,service):
        if not isinstance(service,GuestNICService):raise ValueError("guest NIC required")
        self.s=service
        self.pending=None

    def _clear(self):
        if self.pending:
            req=self.pending["request"]
            if self.s.leases.pending.get(req.role) is req:
                del self.s.leases.pending[req.role]
        self.pending=None

    def _check(self,nic,now):
        try:self.s._check(nic,now)
        except ValueError:
            if self.pending and self.pending["nic"] is not self.s.handle:self._clear()
            raise
        if self.s.f.mode not in (Mode.NAT,Mode.PROXY) or self.s.f.profile(nic.role).address is not None:
            self._clear();raise ValueError("dynamic routed address only")
        q=self.pending
        if q and (q["nic"] is not nic or now>=q["deadline"] or
                  self.s.leases.pending.get(nic.role) is not q["request"]):
            self._clear()

    def guest_frame(self,nic,frame,now):
        self._check(nic,now)
        m=decode(frame,bytes.fromhex(nic.mac.replace(":","")))
        q=self.pending
        if m.kind==DISCOVER:
            if self.s.status(nic,now)["address"] is not None:
                raise ValueError("initial acquisition only")
            if q and q["xid"]==m.xid:
                if q["selected"]:raise ValueError("already requesting")
                return q["offer"]
            self._clear()
            self.pending={"nic":nic,"xid":m.xid,"deadline":now+TTL,
                          "request":self.s.request_address(nic,now),
                          "offer":None,"selected":False}
            return None
        if not q or q["xid"]!=m.xid or q["offer"] is None:
            raise ValueError("no matching offer")
        offer=q["offer"]
        if m.kind!=REQUEST or m.options[54]!=offer.server.packed or m.options[50]!=offer.address.packed:
            raise ValueError("request mismatch")
        q["selected"]=True
        return offer

    def _owner(self,owner,epoch,nic,now):
        self.s.f._check(owner,epoch)
        self._check(nic,now)
        if not self.pending:raise ValueError("no active discovery")
        return self.pending

    def offer_local(self,owner,epoch,nic,now,*,seconds=600):
        q=self._owner(owner,epoch,nic,now)
        if self.s.f.mode!=Mode.NAT:raise ValueError("local allocation on NAT only")
        address=self.s.leases.candidate(q["request"],now)
        if address is None:raise ValueError("pool exhausted")
        return self._offer(q,address,self.s.f.router,seconds,"local")

    def observe_upstream(self,owner,epoch,nic,now,*,address,server,seconds):
        q=self._owner(owner,epoch,nic,now)
        if self.s.f.mode!=Mode.PROXY:raise ValueError("upstream reservation on proxy only")
        # A supervisor observation, never a guest-selected allocation.
        return self._offer(q,IPv4Address(address),IPv4Address(server),seconds,"upstream")

    def _offer(self,q,address,server,seconds,source):
        if q["selected"]:raise ValueError("offer already selected")
        if type(seconds) is not int or not 1<=seconds<=MAX_LEASE or not unicast(server):
            raise ValueError("invalid lease offer")
        if not self.s.leases._available(q["nic"].role,address):
            raise ValueError("address unavailable")
        offer=Offer(address,server,seconds,source)
        if q["offer"] is not None:
            if q["offer"]!=offer:raise ValueError("offer already fixed")
            return q["offer"]
        q["offer"]=offer
        return offer

    def confirm(self,owner,epoch,nic,offer,now,*,conflict_checked=False,upstream_confirmed=False):
        q=self._owner(owner,epoch,nic,now)
        if not q["selected"] or offer is not q["offer"]:
            raise ValueError("unselected or foreign offer")
        if offer.source=="upstream" and upstream_confirmed is not True:
            raise ValueError("upstream reservation not confirmed")
        lease=self.s.observe_address(owner,epoch,q["request"],str(offer.address),now,
                                     source=offer.source,seconds=offer.seconds,
                                     conflict_checked=conflict_checked)
        self._clear()
        return lease

    def abort(self,owner,epoch,nic,now):
        self._owner(owner,epoch,nic,now)
        self._clear()
