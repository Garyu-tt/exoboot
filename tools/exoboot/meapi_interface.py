# SPDX-License-Identifier: GPL-2.0-only
"""Bounded EXUI wire transport through the existing authenticated USB owner.

This module owns pending HTTP deliveries, not theme/configuration state. The
firmware's shared exoboot/interface/wire.c and theme.c remain authoritative.
No device is opened here; only the KVM worker may call service_one().
"""
from collections import deque
from dataclasses import dataclass, field
import re
import struct
import threading
import time
from typing import Optional

OPCODE = 0x21e
ABI = 1
MAGIC = 0x49555845
LIMIT = 480
MAX_GATEWAY_EPOCH = (1 << 64) - 1
FIELD_COUNT = 30
ALL_FIELDS = (1 << FIELD_COUNT) - 1
PROBE, SNAPSHOT, EVENTS, MUTATE, FEATURE_READ, FEATURE_CHANGE = range(1, 7)
PROBE_BODY = struct.pack("<III", OPCODE, PROBE, ABI)
_ID = re.compile(rb"[a-z0-9._/-]{1,95}\Z")


class InterfaceUnavailable(RuntimeError):
    """A bounded request failed; unknown means a sent mutation may have applied."""
    def __init__(self, message, *, unknown=False):
        super().__init__(message)
        self.unknown = bool(unknown)


class InterfaceEpochMismatch(InterfaceUnavailable):
    """Captured client intent belongs to a retired gateway USB session."""


def request_command(body):
    """Validate wire framing before exposing an HMAC signing operation.

    Values/ranges, permissions, leases, CAS and persistence are checked by the
    shared firmware core. This boundary admits only the six defined EXUI wire
    commands, never arbitrary management or update/power operations.
    """
    if type(body) is not bytes or not 12 <= len(body) <= LIMIT:
        raise ValueError("invalid interface body length")
    opcode, command, abi = struct.unpack_from("<III", body)
    if opcode != OPCODE or abi != ABI or not PROBE <= command <= FEATURE_CHANGE:
        raise ValueError("unsupported interface envelope")
    if command in (PROBE, SNAPSHOT):
        valid = len(body) == 12
    elif command == EVENTS:
        valid = len(body) in (28, 44)
        if valid:
            valid = all(struct.unpack_from("<QQ", body, 12))
            if len(body) == 44:
                valid = valid and all(struct.unpack_from("<QQ", body, 28))
    elif command == MUTATE:
        valid = len(body) >= 64
        if valid:
            operation = struct.unpack_from("<I", body, 12)[0]
            epoch, revision, origin, request, transaction, mask = struct.unpack_from("<6Q", body, 16)
            valid = (1 <= operation <= 4 and all((epoch, revision, origin, request, transaction))
                     and not mask & ~ALL_FIELDS and len(body) == 64 + 4 * bin(mask).count("1")
                     and (mask != 0 if operation == 1 else mask == 0))
    else:
        valid = len(body) >= 16
        if valid:
            size = struct.unpack_from("<I", body, 12)[0]
            offset = 16 + size
            ident = body[16:offset]
            valid = (0 < size <= 95 and offset <= len(body) and _ID.fullmatch(ident) is not None
                     and not ident.startswith(b"/") and not ident.endswith(b"/") and b"//" not in ident)
            if command == FEATURE_READ:
                valid = valid and offset == len(body)
            elif valid:
                valid = len(body) >= offset + 48
                if valid:
                    epoch, revision, origin, request, kind, number, text_size = struct.unpack_from("<4QIqI", body, offset)
                    text = body[offset + 48:]
                    valid = (all((epoch, revision, origin, request)) and kind <= 5 and text_size <= 127
                             and len(text) == text_size and b"\0" not in text and (kind == 4 or text_size == 0))
    if not valid:
        raise ValueError("invalid interface command framing")
    return command


def reply_header(data, command):
    """Check a reply envelope without implementing a second theme owner."""
    if type(data) is not bytes or not 16 <= len(data) <= LIMIT:
        raise ValueError("invalid interface reply length")
    magic, abi, returned_command, result = struct.unpack_from("<4I", data)
    if magic != MAGIC or abi != ABI or returned_command != command or result > 14:
        raise ValueError("invalid interface reply envelope")
    if result:
        if len(data) != 16:
            raise ValueError("invalid interface error length")
    elif command == PROBE:
        if len(data) != 40:
            raise ValueError("invalid interface capability length")
        schema, count, registry_abi, capabilities, supported = struct.unpack_from("<4IQ", data, 16)
        if schema != 1 or count != FIELD_COUNT or registry_abi != ABI or not supported or supported & ~ALL_FIELDS:
            raise ValueError("unsupported interface capability schema")
    elif command == SNAPSHOT:
        if len(data) != 64 + 4 * FIELD_COUNT:
            raise ValueError("invalid interface snapshot length")
        epoch, revision, saved, supported, origin, transaction = struct.unpack_from("<6Q", data, 16)
        if (not all((epoch, revision, saved, supported)) or saved > revision or supported & ~ALL_FIELDS
                or (origin == 0) != (transaction == 0)):
            raise ValueError("invalid interface snapshot evidence")
    elif command in (EVENTS, MUTATE):
        if len(data) < 20:
            raise ValueError("invalid interface event length")
        count = struct.unpack_from("<I", data, 16)[0]
        if count > 2 or (command == MUTATE and count != 1):
            raise ValueError("invalid interface event count")
        offset = 20
        for _ in range(count):
            if offset + 60 > len(data):
                raise ValueError("truncated interface event")
            epoch, revision, origin, request, transaction, changed, saved, operation = struct.unpack_from("<7QI", data, offset)
            if (not all((epoch, revision, origin, request, transaction, saved)) or saved > revision
                    or changed & ~ALL_FIELDS or not 1 <= operation <= 4):
                raise ValueError("invalid interface event evidence")
            offset += 60 + 4 * bin(changed).count("1")
        if offset != len(data):
            raise ValueError("unexpected interface event bytes")
    elif command in (FEATURE_READ, FEATURE_CHANGE):
        if len(data) < 32 or not all(struct.unpack_from("<QQ", data, 16)):
            raise ValueError("invalid parameter version")
        if command == FEATURE_CHANGE:
            if len(data) != 32:
                raise ValueError("invalid parameter change length")
        else:
            if len(data) < 48:
                raise ValueError("truncated parameter value")
            kind, number, text_size = struct.unpack_from("<IqI", data, 32)
            if kind > 5 or text_size > 127 or len(data) != 48 + text_size or b"\0" in data[48:] or (kind != 4 and text_size):
                raise ValueError("invalid parameter value framing")
    # The consumer uses the shared decoder (or its strictly read-only browser
    # replica) for value/event semantics. Firmware owner errors pass unchanged.
    return result


@dataclass
class _Delivery:
    body: bytes
    epoch: int
    deadline: float
    mutation: bool
    state: str = "queued"
    done: threading.Event = field(default_factory=threading.Event)
    response: Optional[bytes] = None
    error: Optional[Exception] = None


class InterfaceBroker:
    """One FIFO and one active command; never owns or recreates a USB session."""
    def __init__(self, limit=8, timeout=2.0, clock=time.monotonic):
        if type(limit) is not int or not 1 <= limit <= 8 or not 0 < timeout <= 2.0:
            raise ValueError("invalid interface queue bounds")
        self.lock = threading.Lock()
        self.limit = limit
        self.timeout = timeout
        self.clock = clock
        self.epoch = 0
        self.ready = False
        self.pending = deque()
        self.active = None
        self.client = None
        self.worker_ident = None

    @staticmethod
    def _finish(delivery, state, response=None, error=None):
        if delivery.done.is_set():
            return
        delivery.state, delivery.response, delivery.error = state, response, error
        delivery.done.set()

    def reset(self, epoch):
        with self.lock:
            self.epoch = epoch
            self.ready = False
            self.client = self.worker_ident = None
            for delivery in self.pending:
                self._finish(delivery, "disconnected", error=InterfaceUnavailable("USB session changed; request was not sent"))
            self.pending.clear()
            if self.active is not None:
                self._finish(self.active, "disconnected", error=InterfaceUnavailable(
                    "USB session changed during interface exchange", unknown=self.active.mutation))
                self.active = None

    def attach(self, client, epoch):
        """Probe on the existing worker, after its existing INFO authentication."""
        with self.lock:
            if self.epoch != epoch or self.ready or self.active is not None:
                raise InterfaceUnavailable("interface worker session changed")
        data = client.interface_exchange(PROBE_BODY)
        if reply_header(data, PROBE) != 0:
            raise InterfaceUnavailable("firmware shared interface is unavailable")
        with self.lock:
            if self.epoch != epoch:
                raise InterfaceUnavailable("interface probe belongs to a retired USB session")
            self.client = client
            self.worker_ident = threading.get_ident()
            self.ready = True

    def available(self, epoch):
        with self.lock:
            return self.ready and self.epoch == epoch

    def transact(self, body, expected_epoch=None):
        """HTTP-side admission/wait. It cannot sign or send management bytes."""
        command = request_command(body)
        if expected_epoch is None and command != PROBE:
            raise InterfaceUnavailable("gateway session epoch required; request was not sent")
        if expected_epoch is not None and (type(expected_epoch) is not int or
                                          not 0 <= expected_epoch <= MAX_GATEWAY_EPOCH):
            raise InterfaceUnavailable("invalid gateway session epoch; request was not sent")
        with self.lock:
            # Compare under the same lock used to admit the immutable body.
            # A reconnect between HTTP parsing and here cannot move old UI
            # consent or edits into the new USB owner's queue.
            if expected_epoch is not None and expected_epoch != self.epoch:
                raise InterfaceEpochMismatch("gateway session changed; request was not sent")
            if not self.ready:
                raise InterfaceUnavailable("no authenticated shared-interface USB session")
            # Remove timed-out queued jobs before accounting admission capacity.
            for queued in self.pending:
                if queued.state == "queued" and self.clock() >= queued.deadline:
                    self._finish(queued, "expired", error=InterfaceUnavailable(
                        "interface request expired before dispatch; request was not sent"))
            self.pending = deque(d for d in self.pending if d.state == "queued")
            if len(self.pending) + (self.active is not None) >= self.limit:
                raise InterfaceUnavailable("interface queue is full; request was not sent")
            delivery = _Delivery(body, self.epoch, self.clock() + self.timeout,
                                 command in (MUTATE, FEATURE_CHANGE))
            self.pending.append(delivery)
        delivery.done.wait(self.timeout)
        with self.lock:
            if not delivery.done.is_set():
                started = delivery.state == "running"
                self._finish(delivery, "expired", error=InterfaceUnavailable(
                    "interface deadline expired after dispatch; no automatic retry" if started else
                    "interface deadline expired in queue; request was not sent",
                    unknown=started and delivery.mutation))
            if delivery.error is not None:
                raise delivery.error
            return delivery.epoch, delivery.response

    def service_one(self, client, epoch):
        """At most one FIFO job between KVM chunks, on the same owner thread."""
        with self.lock:
            if not self.ready or self.epoch != epoch:
                return False
            if client is not self.client or threading.get_ident() != self.worker_ident:
                raise RuntimeError("interface exchange attempted outside its USB owner")
            if self.active is not None:
                return False
            delivery = None
            while self.pending:
                candidate = self.pending.popleft()
                if candidate.state != "queued":
                    continue
                if candidate.epoch != epoch or self.clock() >= candidate.deadline:
                    self._finish(candidate, "expired", error=InterfaceUnavailable(
                        "interface request expired before dispatch; request was not sent"))
                    continue
                delivery = candidate
                delivery.state = "running"
                self.active = delivery
                break
            if delivery is None:
                return False
        response = None
        failure = None
        try:
            response = client.interface_exchange(delivery.body)
        except Exception as exc:
            failure = exc
        with self.lock:
            if self.active is delivery:
                self.active = None
            if not delivery.done.is_set():
                if self.clock() >= delivery.deadline:
                    # The worker may win the lock before a delayed HTTP waiter.
                    # Wall-clock expiry still retires this delivery exactly once.
                    self._finish(delivery, "expired", error=InterfaceUnavailable(
                        "interface receipt arrived after its deadline; no automatic retry",
                        unknown=delivery.mutation))
                elif failure is None and self.epoch == epoch and self.ready:
                    self._finish(delivery, "completed", response=response)
                else:
                    self._finish(delivery, "failed", error=InterfaceUnavailable(
                        "interface exchange did not produce a usable receipt; no automatic retry",
                        unknown=delivery.mutation and (not isinstance(failure, InterfaceUnavailable) or failure.unknown)))
            if failure is not None and self.epoch == epoch:
                self.ready = False
                self.client = self.worker_ident = None
                for queued in self.pending:
                    self._finish(queued, "disconnected", error=InterfaceUnavailable(
                        "interface session failed; queued request was not sent"))
                self.pending.clear()
        if failure is not None and not isinstance(failure, InterfaceUnavailable):
            # Preserve the existing KVM transport failure/reconnect policy.
            # The failed delivery is never put back in the queue.
            raise failure
        return True
