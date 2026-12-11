"""Phase-by-phase latency report from a FilmLab desktop log (DFEE_PREVIEW_TIMINGS=1).

A phase starts at each UISCRIPT action (open, stock, sweep, control) and runs to the
next action. Times come from the log line clock (ms). Usage: analyse.py desktop.log [json]
"""
import json, re, statistics, sys
from datetime import datetime

LINE = re.compile(r'^(?:\d{4}-\d\d-\d\d )?(\d\d:\d\d:\d\d\.\d\d\d) \| \w+ \| [^|]+\| (.*)$')


def t_ms(stamp):
    d = datetime.strptime(stamp, '%H:%M:%S.%f')
    return ((d.hour * 60 + d.minute) * 60 + d.second) * 1000 + d.microsecond / 1000


def pct(xs, q):
    if not xs: return None
    xs = sorted(xs); i = min(len(xs) - 1, max(0, round(q / 100 * (len(xs) - 1))))
    return round(xs[i], 1)


def parse(path):
    ev = []
    for raw in open(path, encoding='utf-8', errors='replace'):
        m = LINE.match(raw.rstrip('\n'))
        if m: ev.append((t_ms(m.group(1)), m.group(2)))
    return ev


def phases(ev):
    out, cur = [], None
    for t, msg in ev:
        if msg.startswith('UISCRIPT '):
            step = msg[9:]
            verb = step.split(':', 1)[0]
            if verb in ('open', 'stock', 'sweep', 'control'):
                cur = {'step': step, 't0': t, 'events': []}; out.append(cur)
            if verb == 'sweep':
                a = step.split('=', 1)[1].split(','); cur['drag_ms'] = int(a[2]) * int(a[3])
            continue
        if cur is not None: cur['events'].append((t, msg))
    return out


def kv(msg, key):
    m = re.search(key + r'=([-\d.]+)', msg)
    return float(m.group(1)) if m else None


def summarise(ph):
    req, disp, ready, start = {}, {}, {}, {}
    completes, tiles, stages, opens, discarded = [], [], {}, {}, 0
    for t, msg in ph['events']:
        if msg.startswith('DFEE preview revision '):
            parts = msg.split()
            kind = parts[3]; rev = int(kv(msg, 'revision'))
            if kind == 'request': req.setdefault(rev, t)
            elif kind == 'dispatch': disp[rev] = t
            elif kind == 'ready': ready[rev] = t
            elif kind == 'start': start[rev] = t
            elif kind.startswith('discarded'): discarded += 1
        elif msg.startswith('DFEE preview complete'):
            completes.append({'t': t, 'elapsed': kv(msg, 'elapsed_ms'), 'engine': kv(msg, 'engine_ms')})
        elif msg.startswith('DFEE look tile'):
            tiles.append({'t': t, 'ms': kv(msg, 'ms'), 'id': msg.split()[3]})
        elif msg.startswith('DFEE preview stage'):
            p = msg.split(); stages.setdefault(p[3], []).append(kv(msg, 'ms'))
        elif msg.startswith('DFEE open stage'):
            p = msg.split(); opens.setdefault(p[3], []).append(kv(msg, 'ms'))
        elif msg.startswith('DFEE open decode_raw') or msg.startswith('DFEE open before_preview'):
            opens.setdefault(msg.split()[2], []).append(kv(msg, 'ms'))
    s = {'step': ph['step'], 'inputs': len(req), 'renders': len(completes), 'shown': len(ready),
         'discarded': discarded, 'tiles_in_phase': len(tiles)}
    if not req: return s
    t_first, t_last = min(req.values()), max(req.values())
    final_rev = max(req)
    if final_rev in ready:
        s['first_input_to_final_shown_ms'] = round(ready[final_rev] - t_first)
        s['last_input_to_final_shown_ms'] = round(ready[final_rev] - req[final_rev])
    if ready:
        first_shown = min(ready.values())
        s['first_input_to_first_shown_ms'] = round(first_shown - t_first)
        # Age of each shown frame: how old the input it reflects was when it appeared.
        s['shown_frame_age_ms'] = {'p50': pct([ready[r] - req[r] for r in ready if r in req], 50),
                                   'p95': pct([ready[r] - req[r] for r in ready if r in req], 95)}
        if 'drag_ms' in ph:
            end = t_first + ph['drag_ms']
            during = sorted(v for v in ready.values() if v <= end + 1)
            s['drag_ms'] = ph['drag_ms']
            s['frames_shown_during_drag'] = len(during)
            gaps = [b - a for a, b in zip([t_first] + during, during + [end])]
            s['longest_gap_during_drag_ms'] = round(max(gaps)) if gaps else None
            s['effective_fps_during_drag'] = round(len(during) / (ph['drag_ms'] / 1000), 1)
    waits = [disp[r] - req[r] for r in disp if r in req]
    if waits: s['queue_wait_ms'] = {'p50': pct(waits, 50), 'max': round(max(waits))}
    if completes:
        e = [c['engine'] for c in completes if c['engine'] is not None]
        w = [c['elapsed'] for c in completes if c['elapsed'] is not None]
        s['engine_ms'] = {'p50': pct(e, 50), 'p95': pct(e, 95), 'n': len(e)}
        s['worker_ms'] = {'p50': pct(w, 50), 'p95': pct(w, 95)}
    if tiles:
        s['tile_ms'] = {'p50': pct([x['ms'] for x in tiles], 50), 'max': max(x['ms'] for x in tiles)}
        # A tile running when the phase's first input arrived delays it.
        blocking = [x for x in tiles if x['t'] >= t_first and x['t'] - x['ms'] <= t_first]
        if blocking: s['tile_blocking_first_input_ms'] = round(blocking[0]['t'] - t_first)
    if opens:
        s['open_stages_ms'] = {k: [round(v, 1) for v in vs] for k, vs in opens.items()
                               if k.endswith('total') or k in ('decode_raw', 'before_preview') or 'decode' in k}
    top = sorted(((statistics.median(v), k) for k, v in stages.items() if not k.endswith('total')), reverse=True)[:8]
    s['top_stages_median_ms'] = {k: round(m, 1) for m, k in top}
    return s


def main():
    ev = parse(sys.argv[1])
    rep = [summarise(p) for p in phases(ev)]
    if len(sys.argv) > 2: json.dump(rep, open(sys.argv[2], 'w'), indent=1)
    for r in rep:
        print('\n##', r['step'])
        for k, v in r.items():
            if k != 'step': print('  ', k, '=', v)


if __name__ == '__main__':
    main()
