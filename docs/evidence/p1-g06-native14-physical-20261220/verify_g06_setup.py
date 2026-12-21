#!/usr/bin/env python3
"""Check the G06 setup response before any Xorg start input, offline only."""
import verify_g06_prefix as boot
import verify_g06_readiness as ready


def verify(path, config, stage='setup'):
    boot.check(stage == 'setup', 'setup stage only')
    report, data, sizes = boot.snapshot(path, config, stage)
    boot.check('manifests' not in sizes, 'setup must precede manifests')
    size = sizes['readiness']
    ready.completed(data[:size], sizes)
    response = ready.echo(ready.after_prompt(data, size), 'setup')
    expected = b'G06_XORG_SEALED\r\n' + boot.PROMPT
    boot.check(response in (expected, expected + ready.QUERY), 'setup response or prompt')
    report.update(setup_sealed=True, manifest_entries=0, supervisor_dispatched=False,
                  ready_marker=False, authenticated_client_verified=False)
    return report


if __name__ == '__main__':
    raise SystemExit(boot.cli(__doc__, verify, 'stage', choices=('setup',)))
