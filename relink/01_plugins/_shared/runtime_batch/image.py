import struct,sys
from pathlib import Path
def read(p):
 x=bytearray(p.read_bytes())
 u=lambda a:struct.unpack_from('<I',x,a)[0]
 if x[:4]==b'\x7fELF':
  from elftools.elf.elffile import ELFFile
  with p.open('rb') as stream:
   elf=ELFFile(stream)
   if elf.elfclass!=32 or elf['e_machine']!='EM_ARM' or not elf.little_endian:raise ValueError(p)
   segments=[s for s in elf.iter_segments() if s['p_type']=='PT_LOAD']
   size=max(s['p_vaddr']+s['p_memsz'] for s in segments)
   if not 0<size<=16*1024*1024:raise ValueError(p)
   x=bytearray(size)
   for s in segments:
    a=s['p_vaddr']
    x[a:a+s['p_filesz']]=s.data()
   dyn=elf.get_section_by_name('.dynamic')['sh_addr']
 else:
  m=u(4) or x.index(b'MOD0')
  dyn=m+u(m+4)
 tags={}
 for i in range(dyn,len(x),8):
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
