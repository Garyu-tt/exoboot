"""In-memory TLS 1.3 read-only management qualification harness.

No sockets, listener, live device, remote control or production credentials.
The caller owns MemoryBIO pumping and supplies a dedicated lab channel.
Physical network isolation is NOT established by a successful TLS handshake.
"""
import hashlib
import json
import ssl
from meapi_management_policy import ChannelEvidence
from meapi_network_profiles import ident

ALPN="meapi-status/1"
OPS={b"H":"health",b"N":"network"}

class LabSession:
    """One completed server-side MemoryBIO TLS handshake, one policy session."""
    def __init__(self,peer,policy,pins,now):
        if (not isinstance(peer,ssl.SSLObject) or not peer.server_side
            or peer.context.verify_mode!=ssl.CERT_REQUIRED
            or peer.version()!="TLSv1.3" or peer.selected_alpn_protocol()!=ALPN
            or peer.session_reused):
            raise PermissionError("qualified lab TLS channel required")
        if type(pins) is not dict or len(pins)>64:
            raise ValueError("bounded certificate pins required")
        for fingerprint,principal in pins.items():
            if (type(fingerprint) is not bytes or len(fingerprint)!=32):
                raise ValueError("invalid certificate fingerprint")
            ident(principal)
        der=peer.getpeercert(binary_form=True)
        principal=pins.get(hashlib.sha256(der).digest()) if der else None
        if principal is None:raise PermissionError("peer not pinned")
        self.peer=peer;self.policy=policy
        # True only for the dedicated synthetic MemoryBIO lab. A live
        # transport must independently establish management-only isolation.
        self.session=policy.open(ChannelEvidence(principal,True,True,True),now)
        self.closed=False
    def close(self,now):
        if not self.closed:
            self.policy.close(self.session,now);self.closed=True
    def step(self,now):
        """Process one fixed read opcode, send a bounded TLS response.

        Return False on no input or terminal closure. Any invalid opcode,
        authorization failure or TLS error closes the policy session.
        The caller must discard both BIOs after closure.
        """
        if self.closed:return False
        try:
            op=self.peer.read(1)
        except ssl.SSLWantReadError:return False
        except ssl.SSLError:
            self.close(now);return False
        if op not in OPS:
            self.close(now);return False
        try:
            value=self.policy.read(self.session,OPS[op],now)
            data=json.dumps(value,separators=(",",":"),sort_keys=True).encode("ascii")
            if len(data)>1024:raise ValueError("oversize response")
            wire=len(data).to_bytes(2,"big")+data
            if self.peer.write(wire)!=len(wire):raise ValueError("partial response")
        except (PermissionError,ValueError,ssl.SSLError):
            self.close(now);return False
        return True
