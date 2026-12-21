#!/usr/bin/env python3
"""Compare bounded Linux metadata to specific DTS source records, offline.

This deliberately handles only the pinned single-line declarations and local
overrides below. It does not resolve a DTB, access hardware or load drivers.
"""
import argparse
from copy import deepcopy
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent
HOST = 'd561d15a01e7426a74997d479a4cde2ea87bd9c387f7e19c43884aba51fe4a73'
EXO = 'd55e77ea49607690278cf5ed10bc3d7a241ccfd0'
DT = 'cf785c4c176499b301170d79fe57b77f365b73cd'
ENIGMA = 'b1a2a0b5c0d1cbe6af1a5e73ceadd3a483eb5144'
HEKATE = '9bd664520bfb9a82c49924168b3120cf83678780'
DTS = 'kernel-dts/'
NX = DTS + 'nx-platforms/'
LITE = 'tegra210b01-vali.dts'
COMMON = NX + 'tegra210b01-nx-common.dtsi'
PMIC = NX + 'tegra210b01-nx-pmic.dtsi'
BOARD = {
    'hoag': (DTS + LITE, 25),
    'iowa': (DTS + 'tegra210b01-odin.dts', 26),
    'aula': (DTS + 'tegra210b01-fric.dts', 26),
    'icosa': (NX + 'tegra210-odin-common.dtsi', 37),
}
# Key is the observed Linux address, not a portable bus identifier.
I2C = {
    '0-0018': (PMIC, 510, 'rohm,bm92t', 'bm92t'),
    '0-001c': (COMMON, 865, 'realtek,rt5639', 'rt5640'),
    '0-0036': (PMIC, 485, 'maxim,max17050', 'max17042'),
    '0-004c': (COMMON, 852, 'ti,tmp451', 'nct1008_nct72'),
    '0-006b': (PMIC, 440, 'ti,bq2419x', 'bq2419x'),
    '2-0049': (COMMON, 832, 'stm,ftm4_fts', 'fts_touch'),
    '4-0033': (PMIC, 27, 'maxim,max77812-regulator', 'max77812'),
    '4-003c': (PMIC, 108, 'maxim,max77620', 'max77620'),
}
BUS = '/sys/bus/i2c/devices/'
CLASS = '/sys/class/'


def require(ok, label):
    if not ok:
        raise ValueError(label)


def git(repo, *args):
    env = dict(os.environ, GIT_ALLOW_PROTOCOL='', GIT_NO_LAZY_FETCH='1',
               GIT_NO_REPLACE_OBJECTS='1', GIT_OPTIONAL_LOCKS='0')
    return subprocess.check_output(['git', '-C', repo, *args], env=env)


def source(repo, commit, path):
    return git(repo, 'cat-file', 'blob', commit + ':' + path).decode().splitlines()


def board(lines, n):
    model = re.fullmatch(r'\s*model\s*=\s*"([^"]+)";', lines[n - 1])
    match = re.fullmatch(r'\s*compatible\s*=\s*("[^"]+"(?:,\s*"[^"]+")*);', lines[n])
    require(model and match, 'DTS declaration')
    return model[1], re.findall(r'"([^"]+)"', match[1])


def tree(repo, rev):
    paths = {}
    for entry in git(repo, 'ls-tree', '-rz', rev, '--', 'bdk/').split(b'\0'):
        if entry.endswith((b'.c', b'.h')):
            meta, name = entry.split(b'\t', 1)
            mode, kind, oid = meta.split()
            require(kind == b'blob' and mode in (b'100644', b'100755'), 'source mode')
            paths[name] = oid
    return paths


def host_check(host, identity, nodes):
    require(host['schema'] == 'g09-hoag-linux-v1', 'schema')
    require((host['model'], host['compatible']) == identity, 'board identity')
    require(host['fb0'] == dict(name='tegra_fb', virtual_size='720,1280', stride='2880'), 'fb0')
    require(host['input_names'] == dict(event3='touchscreen', event6='Nintendo Switch Lite Gamepad'),
            'event names')
    links = host['bindings']
    for addr, (path, line, compatible, driver) in I2C.items():
        rows = nodes[path]
        require(rows[line - 2].strip().endswith('@' + addr[-2:] + ' {') and
                rows[line - 1].strip() == 'compatible = "' + compatible + '";', 'source ' + addr)
        require(links[BUS + addr] == dict(driver=driver, of=compatible), 'binding ' + addr)
    require(links[CLASS + 'input/event3/device/device'] == links[BUS + '2-0049'], 'touch')
    require(links[CLASS + 'input/event6/device/device'] ==
            dict(driver='joycon_serdev', of='nintendo,joycon-serdev'), 'pad')
    require(links[BUS + '4-0068'] == dict(driver='dummy', of=None), 'unknown device')
    require(links[CLASS + 'sound/card1/device']['of'] ==
            'nvidia,tegra-audio-t210ref-mobile-rt5640', 'ASoC')
    require(sum(v['of'] is not None for v in links.values()) == 14, 'pair count')


def controls(host, identity, nodes, boards, r20):
    bad = []
    for m in [boards['icosa'], boards['aula'], boards['iowa'], r20]:
        h = deepcopy(host)
        h['model'], h['compatible'] = m
        bad.append(h)
    for k, v in [('compatible', host['compatible'][::-1]), ('fb0', dict(host['fb0'], stride='5120')),
                 ('input_names', dict(host['input_names'], event6='Joy-Con'))]:
        bad.append(dict(host, **{k: v}))
    for key, field, value in [(BUS + '0-001c', 'driver', 'rt5639'),
                              (BUS + '0-0036', 'of', 'maxim,max17042'),
                              (CLASS + 'input/event6/device/device', 'driver', 'hid-nintendo'),
                              (BUS + '4-0068', 'of', 'unverified')]:
        h = deepcopy(host)
        h['bindings'][key][field] = value
        bad.append(h)
    for h in bad:
        try:
            host_check(h, identity, nodes)
        except ValueError:
            continue
        raise ValueError('mutation accepted')
    return len(bad)


def audit(args):
    raw = (HERE / 'host.json').read_bytes()
    require(hashlib.sha256(raw).hexdigest() == HOST, 'host projection hash')
    host = json.loads(raw)
    nodes = {p: source(args.dt, DT, p) for p in (COMMON, PMIC)}
    boards = {k: board(source(args.dt, DT, p), n) for k, (p, n) in BOARD.items()}
    for key, (_, strings) in boards.items():
        require('nintendo,' + key in strings, 'alias ' + key)
    lite = source(args.dt, DT, DTS + LITE)
    power = source(args.dt, DT, NX + 'tegra210b01-vali-power-tree.dtsi')
    require(lite[14].endswith('/tegra210b01-nx-common.dtsi"') and
            lite[18].endswith('/tegra210b01-vali-power-tree.dtsi"') and
            '#include "tegra210b01-nx-pmic.dtsi"' in power, 'includes')
    for idx, name, status in [(36, 'joyconr', 'disabled'), (47, 'joyconl', 'disabled'),
                              (51, 'sio', 'okay')]:
        require(lite[idx-1].strip() == name + ' {' and
                lite[idx].strip() == 'status = "' + status + '";', 'Vali ' + name)
    require(nodes[COMMON][596].strip() == 'sio {' and
            nodes[COMMON][599].strip() == 'compatible = "nintendo,joycon-serdev";', 'common SIO')
    en_path = 'source-snapshots/r20/arch/arm64/boot/dts/nvidia/' + LITE
    r20 = board(source(args.enigma, ENIGMA, en_path), 7)
    identity = boards['hoag']
    require(r20 == (identity[0], identity[1] + ['nvidia,tegra210']), 'R20 fallback')
    host_check(host, identity, nodes)
    rejected = controls(host, identity, nodes, boards, r20)

    exo = tree(args.exoboot, EXO)
    hekate = tree(args.hekate, HEKATE)
    shared = len(exo.keys() & hekate.keys())
    same = len(exo.items() & hekate.items())
    require((len(exo), len(hekate), shared, same) == (365, 292, 292, 236), 'BDK comparison')
    return dict(host_sha256=HOST, boards=boards, enigma_r20=r20,
                sources=dict(dt=DT, hekate=HEKATE, enigma=ENIGMA, exoboot=EXO),
                bdk_ch=dict(exoboot=len(exo), hekate=len(hekate), shared=shared, identical=same),
                matched_i2c_declarations=len(I2C), bindings=len(host['bindings']),
                negative_controls=rejected, scope='named Linux links and pinned source declarations')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['dt', 'hekate', 'enigma', 'exoboot']:
        parser.add_argument('--' + name, required=True, type=Path)
    print(json.dumps(audit(parser.parse_args()), sort_keys=True, indent=2))
