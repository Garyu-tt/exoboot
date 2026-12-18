#!/usr/bin/env python3
"""Offline observation of a one-shot challenge; never opens a FIFO or controls hardware."""
import argparse
import hashlib
import json
from pathlib import Path
import re


def observe(receipt, before, serial):
    nonce = receipt["nonce"]
    if not re.fullmatch(r"[0-9a-f]{32}", nonce):
        raise ValueError("invalid nonce")
    offset = receipt["observed_prompt_bytes"]
    if (len(before) != offset or
            hashlib.sha256(before).hexdigest() != receipt["serial_before_sha256"] or
            not before.endswith(b"skrillex-p0# ") or not serial.startswith(before)):
        raise ValueError("serial prefix does not match the pinned pre-delivery prompt")
    # Inspect only new raw UART bytes; preserve the complete original input files.
    tail = serial[offset:].replace(b"\r\n", b"\n")
    begin = b"P0-BEGIN:" + nonce.encode()
    end = b"P0-END:" + nonce.encode()
    expected = [begin, b"x86_64", b"6.12.117-skrillex-p0", b"P0-ARITH:346", end]
    flags = [bool(re.search(rb"(?m)^" + re.escape(line) + rb"$", tail)) for line in expected]
    block = re.search(rb"(?m)^" + b"\n".join(re.escape(line) for line in expected) + rb"\n", tail)
    prompt_after = bool(block and re.search(rb"(?m)^skrillex-p0# (?=$|\n)", tail[block.end():]))
    return {
        "schema": "p0-guest-response-observation-v1",
        "nonce": nonce,
        "serial_sha256": hashlib.sha256(serial).hexdigest(),
        "serial_bytes": len(serial),
        "observed_tail_bytes": len(serial) - offset,
        "fresh_begin_line": flags[0],
        "standalone_x86_64": flags[1],
        "standalone_expected_kernel": flags[2],
        "computed_arithmetic_line": flags[3],
        "fresh_end_line": flags[4],
        "ordered_contiguous_response_block": bool(block),
        "subsequent_standalone_prompt": prompt_after,
        "complete_expected_response_pattern": bool(block and prompt_after),
        "delivery_writer_status": receipt.get("writer_status"),
        "delivery_identity_after_valid": receipt.get("identity_after_valid"),
        "guest_acceptance_claimed": False,
        "qualification": "Pattern observation only. Echoed command text cannot satisfy these complete anchored lines. Confirm the physical source, runner identity and screen separately; this does not assert uncaptured machine state or panel visibility.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("before_serial", type=Path)
    parser.add_argument("current_serial", type=Path)
    args = parser.parse_args()
    result = observe(json.loads(args.receipt.read_text()), args.before_serial.read_bytes(), args.current_serial.read_bytes())
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
