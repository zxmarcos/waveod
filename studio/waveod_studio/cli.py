"""Command line: the same operations as the app, for scripts and quick checks."""
import argparse
import sys

from waveod_studio import backup, flashmap, nam, pack
from waveod_studio.i18n import tr
from waveod_studio.remote import owner
from waveod_studio.protocol import FLASH_SIZE, LAT_ROUTE_NAMES, LAT_ROUTES, PLACES, Pedal
from waveod_studio.wvpreset import preset_label


def num(s):
    return int(s, 0)


def bar(done, total):
    print('\r%d / %d' % (done, total), end='', flush=True)


def preset_index(s):
    """'01A'..'60D' or a number (0..239)"""
    s = s.strip().upper()
    if len(s) >= 2 and s[-1] in 'ABCD' and s[:-1].isdigit():
        i = (int(s[:-1]) - 1) * 4 + 'ABCD'.index(s[-1])
    else:
        i = int(s, 0)
    if not 0 <= i < 240:
        raise argparse.ArgumentTypeError(s)
    return i


def print_plan(items):
    for it in items:
        what = it['name'] or (('%#010x' % it['src']) if it['type'] == 'module' else '')
        where = '' if it['dst'] is None or it['type'] == 'module' else ' -> %d' % (it['dst'] + 1)
        src = '' if it['type'] == 'module' else ' %d' % (it['src'] + 1)
        print('%-6s%-4s %-18s %-9s%s' % (it['type'], src, what, it['action'], where))


def main(argv):
    ap = argparse.ArgumentParser(prog='waveod_studio')
    ap.add_argument('--port', help=tr('py.cli_port'))
    sub = ap.add_subparsers(dest='cmd', required=True)
    sub.add_parser('info')
    sub.add_parser('list')
    b = sub.add_parser('backup'); b.add_argument('file')
    r = sub.add_parser('restore'); r.add_argument('file')
    d = sub.add_parser('dump'); d.add_argument('file')
    d.add_argument('--all', action='store_true'); d.add_argument('--start', type=num, default=0)
    d.add_argument('--length', type=num, default=0x20000)
    lt = sub.add_parser('latency', help=tr('py.cli_latency'))
    lt.add_argument('route', nargs='?', default='L', choices=sorted(LAT_ROUTES))
    sub.add_parser('clone', help=tr('py.cli_clone'))
    n = sub.add_parser('nam', help=tr('py.cli_nam'))
    n.add_argument('model'); n.add_argument('--slot', type=int, required=True, help='1..10')
    n.add_argument('--name', help=tr('py.cli_nam_name'))
    n.add_argument('--44k', dest='native', action='store_true', help=tr('py.cli_44k'))
    pe = sub.add_parser('pack-export', help=tr('py.cli_pack_export'))
    pe.add_argument('preset', type=preset_index, help='01A..60D'); pe.add_argument('file')
    pi = sub.add_parser('pack-import', help=tr('py.cli_pack_import'))
    pi.add_argument('file'); pi.add_argument('preset', type=preset_index, help='01A..60D')
    pi.add_argument('--dry-run', action='store_true', help=tr('py.cli_pack_dry'))
    pi.add_argument('--install-modules', action='store_true', help=tr('py.cli_pack_install'))
    a = ap.parse_args(argv)
    if a.cmd == 'nam':
        data, info = nam.capture(a.model, a.native)
        print(tr('py.cli_nam_info', file=a.model, weights=info['weights'], rate='%g' % info['sample_rate'],
                 runs=info['runs_at'], bytes=info['bytes']))
    if not owner.claim_studio(wait_for_pedal=5.0):
        print(tr('py.link_busy'), file=sys.stderr)
        return 1
    with Pedal(a.port) as p:
        if a.cmd == 'clone':
            for s in p.clones():
                print('%2d %s' % (s['slot'] + 1, s['name']))
        elif a.cmd == 'nam':
            p.write_clone(a.slot - 1, a.name or nam.default_name(a.model), data)
            print(tr('py.cli_slot_written', n=a.slot))
        elif a.cmd == 'info':
            for k, v in p.info().items():
                print('%-10s %s' % (k, v))
        elif a.cmd == 'list':
            for e in p.presets():
                print('%s %s %-17s %s' % (preset_label(e['index']), '*' if e['active'] else ' ', e['name'],
                                         PLACES.get(e['place'])))
        elif a.cmd == 'backup':
            m = backup.save(p, a.file, bar)
            print('\n%s: %d presets' % (a.file, len(m['presets'])))
        elif a.cmd == 'restore':
            n = backup.restore(p, a.file, bar)
            print('\n' + tr('py.cli_restored', n=n))
        elif a.cmd == 'dump':
            start, length = (0, FLASH_SIZE) if a.all else (a.start, a.length)
            data = p.dump(start, length, bar)
            open(a.file, 'wb').write(data)
            print('\n%s: %d bytes' % (a.file, len(data)))
            if len(data) == FLASH_SIZE:
                for name, lo, hi, n, last in flashmap.summary(data):
                    print('%-32s %06X-%06X %9d  %s' % (name, lo, hi, n, '%06X' % last if last is not None else '-'))
        elif a.cmd == 'pack-export':
            m = pack.export(p, a.preset, a.file, bar)
            print('\n%s: %s (%d / %d / %d)' % (a.file, m['preset']['name'], len(m['clones']), len(m['irs']),
                                              len(m['modules'])))
        elif a.cmd == 'pack-import':
            pk = pack.read(a.file)
            choices = {}
            if a.install_modules:
                choices = {'module:%08x' % m['id']: 'install' for m in pk.manifest['modules'] if m.get('file')}
            items = pack.plan(pk, pack.survey(p, pk), choices)
            print_plan(items)
            if a.dry_run:
                return 0 if pack.ready(items) else 1
            pack.apply(p, pk, a.preset, choices, bar)
            print('\n' + tr('py.cli_pack_done', label=preset_label(a.preset)))
        elif a.cmd == 'latency':
            r = p.measure_latency(LAT_ROUTES[a.route], bar)
            print('\n%s: %s' % (LAT_ROUTE_NAMES[LAT_ROUTES[a.route]], r['status_text']))
            if r['runs']:
                print(tr('py.cli_lat_result', mean='%.2f' % r['mean'], ms='%.3f' % r['ms'], runs=r['runs'],
                         min='%.2f' % r['min'], max='%.2f' % r['max'], match='%.0f' % (r['match'] * 100),
                         level=', %d dBFS' % r['level_db'] if a.route != 'PRESET' else ''))
                if a.route != 'PRESET':
                    print(tr('py.cli_lat_parts', buffers=r['buffers'], conv='%.2f' % (r['mean'] - r['buffers']),
                             ms='%.3f' % ((r['mean'] - r['buffers']) * 1000.0 / r['rate'])))
            return 0 if r['status'] in (2, 3) else 1
    return 0
