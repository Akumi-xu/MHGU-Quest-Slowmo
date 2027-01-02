from image import read,Path,struct,sys
import os,json,subprocess,shutil,re,concurrent.futures
here=Path(__file__).resolve().parent
root=here.parents[2]
run,sdk=map(lambda p:Path(p).resolve(),sys.argv[1:3])
assert run.parent==root/'02_build/latest/runs' and (run/'.mhgu-task').exists()
inputs=run/'mixed-inputs' if '--mixed' in sys.argv else root/'02_build/制作资料/Runtime批量移植/inputs'
meta=json.loads((inputs/'sources.json').read_text('utf8'))
meta.pop('rise_charge_blade_180',None)
meta.pop('native_mod_menu_android',None)
if '--mixed' not in sys.argv:
 for retired in ('rathian_ride','free_transmog','monster_hide','monster_teleport','progressive_sharpen','palico_no_aggro'):
  meta.pop(retired,None)
local=set()
for unit in ('runtime.c','hud.inc','services.inc'):
 local.update(re.findall(r'case svc_(\w+):',(here/unit).read_text('utf8')))
# GU 1.4.0 main .rel.plt slots. Read the game's own resolved pointers via RM.
slots=dict(nnosInitializeMutex=0x1838a14,nnosUnlockMutex=0x1838a2c,nnosLockMutex=0x1838a30,
 _ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE=0x1838260,
 _ZN2nn2fs9CloseFileENS0_10FileHandleE=0x1838268,
 _ZN2nn2fs12GetEntryTypeEPNS0_18DirectoryEntryTypeEPKc=0x1838278,
 _ZN2nn2fs10CreateFileEPKcx=0x183827c,
 _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci=0x1838280,
 _ZN2nn2fs11SetFileSizeENS0_10FileHandleEx=0x1838284)
controls={'gu_mod_control_teleport','gu_mod_control_bow','gu_mod_control_hp',
          'gu_native_menu_cheats_v1','gu_native_menu_damage_display_v1','gu_native_menu_damage_settings_v1'}
events={'forge_nnosSignalLightEvent':0x249a230,'forge_nnosWaitLightEvent':0x249a3f8}
def binding(n):
 if n in local:return 'svc_'+n,'',0
 if n in slots:return 'svc_game','',slots[n]
 if n in events:return 'svc_event','',events[n]
 if n in controls:return 'svc_control',n,0
 raise ValueError('No Runtime binding for '+n)
def build(name):
 info=meta[name]
 key=name.replace('_','-') if not name.startswith('native_mod_menu') else 'native-menu'
 if name=='rise_mobile_medicine':
  # The retained gameplay image is unchanged. Version the native bridge separately.
  if info['version']!='2.1.0':raise ValueError('Review Mobile Medicine hook signatures for this input')
  info=dict(info,version='2.2')
 src=inputs/name/'romfs'
 nro=next((src/'nativeNX/plugins').glob('*.elf' if '--mixed' in sys.argv and name!='rathian_ride' else '*.nro'))
 if '--mixed' not in sys.argv and name=='bow_spread':nro=root/'01_plugins'/name/(name+'.nro')
 x,syms,rel,tags=read(nro)
 symbols={n:v for n,v,s in syms if s}
 work=run/name
 work.mkdir(exist_ok=True)
 def u(a):return struct.unpack_from('<I',x,a)[0]
 elf=nro.suffix=='.elf'
 assert elf or x[16:20]==b'NRO0' and x[u(4):u(4)+4]==b'MOD0'
 size=len(x) if elf else u(48)+u(52)+u(56)
 assert len(x)<=size<=16*1024*1024
 fixes=[];imports=[]
 for off,t,(n,v,sec) in rel:
  assert off%4==0 and off+4<=len(x)
  if t==23:fixes.append(off)
  elif t in (2,21,22) and sec:
   struct.pack_into('<I',x,off,v+(u(off) if t==2 else 0)); fixes.append(off)
  elif t in (21,22) and n.isidentifier():
   imports.append((off,n))
  else:raise ValueError((n,t))
 # Only the relocated ARM sections are used. Remove loader header and dynamic binding tables.
 for a,b in [(0,0 if elf else 128),(tags[6],16*len(syms)),(tags[5],tags[10]),(tags.get(17,0),tags.get(18,0)),(tags.get(23,0),tags.get(2,0))]:
  assert a+b<=len(x)
  x[a:a+b]=bytes(b)
 with (work/'logic.h').open('w',encoding='ascii') as f:
  def emit(v):print(v,file=f)
  emit('#define NEED_SAVE '+str(int(any(n=='forge_fs_mountSaveData' for _,n in imports))))
  emit('#define MONSTERS '+str(int(name=='monster_hide')))
  emit(f'#define ID "{key}"')
  emit('#define MENU '+str(int(key=='native-menu')))
  if name=='rise_mobile_medicine':
   emit('#define RISE_MOBILE_MEDICINE 1')
  if name in ('rathian_ride','free_transmog'):
   emit('#define '+name.upper()+' 1')
  if name=='free_transmog' and '--mixed' in sys.argv:
   for sym,macro in [('free_transmog_wardrobe','FT_WARDROBE_STATE'),('free_transmog_editor','FT_EDITOR_STATE')]:
    state=symbols[sym]
    if state%4 or not 0<state<=size-4:raise ValueError('Bad '+sym+' offset')
    emit('#define '+macro+' '+str(state))
  if name=='progressive_sharpen' and '--mixed' in sys.argv:
   emit('#define EXPECT_SHARPEN_ACTION 1')
  if name=='palico_no_aggro' and '--mixed' in sys.argv:
   emit('#define EXPECT_PALICO_TARGETS 1')
  for n in 'forge_onLoad forge_onInit forge_onUpdate forge_onImGuiFreeRender forge_onImGuiRender gu_native_mod_switch_v1 gu_native_mod_settings_v1 gu_mod_control_teleport gu_mod_control_bow'.split():
   emit('#define ENTRY_'+n+' '+str(symbols.get(n,0)))
  emit('enum {svc_game,svc_event,svc_control,'+','.join('svc_'+n for n in sorted(local))+'};')
  emit('static const struct {unsigned off,op; unsigned addr; const char *name;} refs[]={')
  for o,n in imports:
   op,label,addr=binding(n)
   emit('{%d,%s,%d,"%s"},'%(o,op,addr,label))
  emit('};')
  emit('static const unsigned reloc[]={'+','.join(map(str,fixes+[0]))+'};')
  emit('static unsigned char image[%d]='%(size+112))
  raw=x.rstrip(b'\0')
  for i in range(0,len(raw),256):emit('"'+''.join('\\x%02x'%v for v in raw[i:i+256])+'"')
  emit(';')
 for platform in ['Windows','Android']:
  if platform not in sys.argv[3:]:continue
  android=platform=='Android'

  dest=run/platform/'runtime_mods'/key
  dest.mkdir(parents=True,exist_ok=True)
  lib='lib'+key+'.so' if android else key+'.dll'
  cc=root/'.tools/android-ndk-r27c/toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe' if android else Path(os.environ['RELINK_CC']) if os.name=='nt' else None
  flags=['--target=aarch64-linux-android29','-fPIC','-fvisibility=hidden','-Wl,-z,defs,-z,max-page-size=16384,-soname,'+lib,'-ldl','-lm'] if android else []
  if os.name!='nt':
   cc=os.environ['MHGU_ANDROID_CLANG'] if android else shutil.which('x86_64-w64-mingw32-gcc')
   if not android:flags+=['-Wno-misleading-indentation','-Wno-cast-function-type','-static','-static-libgcc','-s']
  subprocess.run([cc,'-shared','-O2','-Wall','-Werror','-Wno-unused-function','-I',sdk/'runtime','-I',work,'-I',root/'01_plugins/rise_switch_axe/runtime',here/'runtime.c',*flags,'-o',dest/lib],check=True)
  # Catch accidental host lookups and compiler runtime dependencies before staging.
  forbidden=rb'(?:forge_\w+|hle_\w+|loader_\w+|gu_native_cheat_menu\.dll|libwinpthread-1\.dll)\0'
  match=re.search(forbidden,(dest/lib).read_bytes(),re.I)
  if match:raise ValueError((key,platform,match.group()))
  (dest/'mod.ini').write_text(f'[mod]\nid = {key}\nversion = {info["version"]}\ngame = 1.4.0\nkind = native\napi = 1\nnative = {lib}\nnative_abi_min = 17\nnative_abi_max = 17\n',encoding='ascii')
  if not (dest/'romfs').exists():
   shutil.copytree(src,dest/'romfs',ignore=shutil.ignore_patterns('*.nro','*.elf'))
  print(platform,key,len(fixes),len(imports),flush=True)
if __name__=='__main__':
 names=[n for n in sys.argv[3:] if n not in ('Windows','Android','--mixed')] or list(meta)
 unknown=set(names)-meta.keys()
 if unknown:raise ValueError(('Unknown or stale input. Check mixed.py flags',unknown))
 with concurrent.futures.ThreadPoolExecutor(4) as pool:list(pool.map(build,names))
