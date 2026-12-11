import sys, re
import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from analyse import parse
ev = parse(sys.argv[1])
rows=[]
# An open starts at a script "open:" or at an arrow "key:" (sequential browsing:
# 16777236 Right = next photo, 16777234 Left = previous).
def is_start(m): return m.startswith('UISCRIPT open:') or m.startswith('UISCRIPT key:')
def name_of(m):
    if m.startswith('UISCRIPT open:'): return m.split('/')[-1]
    return {'16777236': '(next)', '16777234': '(previous)'}.get(m.split(':', 1)[1].strip(), '(key)')
for i,(t,m) in enumerate(ev):
    if is_start(m):
        name=name_of(m); stages={}
        for t2,m2 in ev[i+1:]:
            if is_start(m2): break
            if m2.startswith('DFEE open from_prefetch'): stages['from_prefetch']=1
            if m2.startswith('DFEE open stage') or m2.startswith('DFEE open decode_raw') or m2.startswith('DFEE open before'):
                k=m2.split()[3] if m2.startswith('DFEE open stage') else m2.split()[2]
                stages[k]=float(re.search(r'ms=([\d.]+)',m2).group(1))
            if 'preview revision ready' in m2:
                rows.append((name, round(t2-t), stages)); break
        else: rows.append((name,None,stages))
        if not rows or rows[-1][0]!=name: rows.append((name,None,stages))
for n,l,s in rows:
    keep={k:round(v) for k,v in s.items() if k in('select_decode_draft','select_file_total','before_preview','select_cache_session_state') or 'analy' in k or k=='from_prefetch'}
    print(f'{n:16s} open->shown {l} ms  {keep}')
