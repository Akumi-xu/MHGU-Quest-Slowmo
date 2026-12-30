import struct,sys
from pathlib import Path
def read(p):
 x=bytearray(p.read_bytes())
 u=lambda a:struct.unpack_from('<I',x,a)[0]
 m=u(4) or x.index(b'MOD0')
 tags={}
 for i in range(m+u(m+4),len(x),8):
  if not u(i):break
  tags[u(i)]=u(i+4)
 syms=[]
 for i in range(u(tags[4]+4)):
  a=tags[6]+i*16
  n=tags[5]+u(a)
  syms.append((x[n:x.index(0,n)].decode(),u(a+4),u(a+12)>>16))
 rel=[]
 for t,z in [(17,18),(23,2)]:
  for i in range(tags.get(t,0),tags.get(t,0)+tags.get(z,0),8):
   rel.append((u(i),u(i+4)&255,syms[u(i+4)>>8]))
 return x,syms,rel,tags
if __name__=='__main__':
 seen=set()
 for path in sys.argv[1:]:
  p=Path(path)
  x,syms,rel,tags=read(p)
  imp={n for _,_,(n,v,s) in rel if not s and n}
  print(p.name,len(x),len(rel),' '.join(n for n,v,s in syms if s and n)[:190],'+',' '.join(sorted(imp-seen)))
  seen.update(imp)
