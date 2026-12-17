# SPDX-License-Identifier: GPL-2.0-only
"""Explicit synthetic read-only owner for Chromium QA; never imports USB.

The real gateway, broker and browser codecs are exercised. This small fixture
emits bounded existing ABI receipts; it is not a replacement firmware owner.
Changes below are driven by the test, never by a browser mutation endpoint.
"""
import struct
import threading

from meapi_interface import ABI, MAGIC, PROBE, SNAPSHOT, EVENTS, request_command


class SyntheticTheme:
    def __init__(self):
        self.lock = threading.Lock()
        self.epoch, self.revision, self.saved = 7, 1, 1
        self.origin = self.transaction = 0
        self.supported = (1 << 30) - 1
        self.values = [0] * 30
        self.values[:8] = [0x0A0E15, 0x131A24, 0x141D29, 0x293749,
                           0x153D50, 0x65CFFF, 0xE4EAF2, 0x9DAFC3]
        for field, value in {16:255,17:100,18:12,19:44,21:3,22:120,
                             25:0x65CFFF,26:0x153D50,27:0x0A0E15,29:1}.items():
            self.values[field] = value
        self.journal = []
        self.calls = []

    @staticmethod
    def reply(command, data=b"", result=0):
        return struct.pack("<4I", MAGIC, ABI, command, result) + data

    def preview(self, changes):
        with self.lock:
            mask = 0
            for field, value in sorted(changes.items()):
                if self.values[field] != value:
                    self.values[field] = value
                    mask |= 1 << field
            self.revision += 1
            self.origin, self.transaction = 20, 30
            data = struct.pack("<7QI", self.epoch, self.revision, self.origin,
                100 + self.revision, self.transaction, mask, self.saved, 1)
            data += b"".join(struct.pack("<I", self.values[i]) for i in range(30) if mask & (1 << i))
            self.journal.append((self.revision, data))

    def interface_exchange(self, body):
        command = request_command(body)
        with self.lock:
            self.calls.append(command)
            if command == PROBE:
                return self.reply(command, struct.pack("<4IQ", 1, 30, ABI, 2, self.supported))
            if command == SNAPSHOT:
                data = struct.pack("<6Q", self.epoch, self.revision, self.saved,
                    self.supported, self.origin, self.transaction)
                return self.reply(command, data + struct.pack("<30I", *self.values))
            if command == EVENTS:
                epoch, revision = struct.unpack_from("<2Q", body, 12)
                if epoch != self.epoch or revision > self.revision:
                    return self.reply(command, result=13)
                items = [data for rev, data in self.journal if rev > revision]
                if len(items) > 2:
                    return self.reply(command, result=13)
                return self.reply(command, struct.pack("<I", len(items)) + b"".join(items))
            raise AssertionError("Read-only browser attempted a mutation")


class ThemeWorker:
    def __init__(self, session, view):
        self.session, self.view, self.owner = session, view, SyntheticTheme()
        self.stop, self.ready = threading.Event(), threading.Event()
        self.errors = []
        self.thread = threading.Thread(target=self.run, name="synthetic-theme-owner")

    def run(self):
        try:
            epoch = self.session.epoch
            self.session.interface.attach(self.owner, epoch)
            self.view.interface_changed(epoch)
            self.ready.set()
            while not self.stop.is_set():
                self.session.interface.service_one(self.owner, epoch)
                self.stop.wait(.002)
        except Exception as error:
            self.errors.append(repr(error))
            self.ready.set()

    def start(self):
        self.thread.start()
        assert self.ready.wait(2) and not self.errors, self.errors

    def close(self):
        self.stop.set()
        self.thread.join(3)
        assert not self.thread.is_alive() and not self.errors, self.errors
