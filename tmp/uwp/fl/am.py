import re,json
def names(f):
    o={}
    for c,n in re.findall(r'\|\s*([0-9A-Fa-f]{4})\s*\|\s*([^|\n]+?)\s*\|',open(f).read()):
        m=re.search(r'"([^"]+)"',n); o[int(c,16)]=(m.group(1) if m else n)
    return o
A=names('/tmp/uwp/fl/mdl2.md'); B=names('/tmp/uwp/fl/fluent.md'); S={**A,**B}
base={}
for style in ('reg','fil'):
    for k,v in json.load(open('/tmp/uwp/fl/%s.json'%style)).items():
        m=re.match(r'ic_fluent_(.+)_(\d+)_(regular|filled)$',k)
        if m: base.setdefault((m.group(1),style),{})[int(m.group(2))]=v
def snake(n): return re.sub(r'(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])|(?<=[a-zA-Z])(?=\d)','_',n).lower()
