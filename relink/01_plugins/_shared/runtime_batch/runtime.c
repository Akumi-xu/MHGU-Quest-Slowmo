#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__ANDROID__) 
#define _GNU_SOURCE 1
#include <dlfcn.h>
#else
#error Unsupported Runtime Mod target
#endif
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include "mod_native.h"
typedef RmGuestFrame Cpu;
static const RmHostApi *host;

#include "../../rise_switch_axe/runtime/platform.h"
#include "logic.h"
#include "memory.inc"
static uint32_t base_arm;
static RmGuestCallbackAddFn bind_fn;
static RmCallArmFn arm;
static uint32_t bind_guest(RmGuestCallbackFn fn,void *user,uint32_t original) {
    RmGuestCallback cb={sizeof cb,1,original,fn,user};
    uint32_t entry=0;
    return bind_fn(host,&cb,&entry)?0:entry;
}
/* Preserve the incoming call only at reviewed sites for this particular
 * module. Other batch mods can intentionally change the same argument. */
enum { KEEP_CALL_ARGS=-1, FORWARD_REGISTERS=-2 };
static int edited_register(uint32_t offset) {
#ifdef RATHIAN_RIDE
    /* Camera, body attack, hunter hit (including four original stack args), HUD text. */
    if(offset==0x021a90 || offset==0x07dc2c || offset==0x176ad0 || offset==0x55bac0)
        return KEEP_CALL_ARGS;
#endif
#ifdef FREE_TRANSMOG
    if(offset==0x55bac0 || offset==0x2861f0 || offset==0x28799c || offset==0x28a30c ||
       offset==0x283bb8 || offset==0x28a1dc || offset==0x28e15c || offset==0x51bed0)
        return KEEP_CALL_ARGS;
    if(offset==0x2899fc)return 2; /* only the requested model can change */
#endif
#ifdef RISE_MOBILE_MEDICINE
    switch(offset) {
    case 0x2a5ce4: /* item_run_stamina changes s0, never an integer argument */
    case 0x2e9720: /* movement is applied to the hunter */
    case 0x2f0c9c: /* observe health changes, preserve any upstream reduction */
    case 0x955c84: /* evaluate both skeleton passes with the original inputs */
    case 0x956aa0:
        return KEEP_CALL_ARGS;
    }
#endif
    return FORWARD_REGISTERS;
}
typedef struct {uint32_t target,entry,next; int handle,edit;} Binding;
static Binding hooks[256];
static unsigned used;
typedef struct Chain {Binding *b; RmCallHandle *call; int called; struct Chain *parent;} Chain;
static _Thread_local Chain *active;
static void around_arm(RmCallHandle *call,const RmHostApi *api,void *user) {
    Chain frame={user,call,0,active};
    active=&frame;
    RmArmEntry spec={sizeof spec,1,frame.b->entry};
    if(arm(api,call,&spec)&&!frame.called) api->call_next(api,call);
    active=frame.parent;
}
static int next_arm(const RmHostApi *api,void *user,Cpu *c) {
    Chain *f=active;
    if(!f || f->b!=user || f->called)return RM_GUEST_ORIGINAL;
    f->called=1;
    if(f->b->edit==FORWARD_REGISTERS){
        for(int j=0;j<4;j++) if(api->call_set_arg(api,f->call,j,c->r[j]))return RM_GUEST_ORIGINAL;
    }else if(f->b->edit>=0){
        int j=f->b->edit;
        uint32_t old;
        if(api->call_arg(api,f->call,j,&old))return RM_GUEST_ORIGINAL;
        if(old!=c->r[j] && api->call_set_arg(api,f->call,j,c->r[j]))return RM_GUEST_ORIGINAL;
    }
    // consume(player,item,amount,flags,extra) uses one AAPCS stack argument.
    if(f->b->target==0x5015e0 && api->call_set_arg(api,f->call,4,LD32(c->sp)))return RM_GUEST_ORIGINAL;
    if(api->call_next(api,f->call))return RM_GUEST_ORIGINAL;
    api->call_result(api,f->call,&c->r[0]);
    return RM_GUEST_RETURN;
}

static uint32_t bind_arm(uint32_t target,uint32_t entry) {
    if(used>=256) return 0;
    Binding *b=hooks+used;
    b->target=target;b->entry=entry;
    b->edit=edited_register(target-host->game_base(host));
    char msg[192];
    if(host->hook_add_addr(host,target,RM_HOOK_AROUND,0,around_arm,b,0,&b->handle)){
        snprintf(msg,sizeof msg,"hook %x failed: %.130s",target,host->last_error(host));
        host->log(host,3,msg);return 0;
    }
    b->next=bind_guest(next_arm,b,target);
    if(!b->next){host->hook_remove(host,b->handle);return 0;}
    used++;return b->next;
}
static int ready,failed,menu_open;
static unsigned npatch;
static struct {unsigned ptr; int handle;uint8_t data[64];} patches[128];
#include "hud.inc"
RM_NATIVE_EXPORT unsigned batch_control(unsigned n){
    const unsigned table[]={ENTRY_gu_native_mod_switch_v1,ENTRY_gu_native_mod_settings_v1,ENTRY_gu_mod_control_teleport,ENTRY_gu_mod_control_bow};
    return ready && n<4 && table[n]?base_arm+table[n]:0;
}
static unsigned control(const char *key,unsigned kind){
    if(!host->mod_loaded(host,key))return 0;
    char name[128];unsigned (*fn)(unsigned);
#ifdef _WIN32
    snprintf(name,sizeof name,"%s.dll",key);
    HMODULE module=GetModuleHandleA(name);
    if(!module)return 0;
    fn=(void*)GetProcAddress(module,"batch_control");
#else
    snprintf(name,sizeof name,"lib%s.so",key);
    void *module=dlopen(name,RTLD_NOLOAD|RTLD_NOW);
    if(!module)return 0;
    fn=dlsym(module,"batch_control");dlclose(module);
#endif
    return fn?fn(kind):0;
}
static unsigned legacy;
static unsigned lookup(unsigned index,unsigned field){
    if(index==UINT32_MAX)return 0x47554d02;
    static const char *keys[]={"palico-no-aggro","quest-slowmo","progressive-sharpen","bow-spread","monster-teleport"};
    for(unsigned i=0;i<sizeof keys/sizeof keys[0];i++){
        unsigned sw=control(keys[i],0),opt=control(keys[i],1);
        if(field==2){if(index==sw||(i==3&&index==control(keys[i],3)))return opt;continue;}
        if(!sw&&!opt)continue;
        if(!index--)return field==0?sw:opt;
    }
    if(legacy){
        unsigned args[]={index,field},out=0;
        if(!host->guest_exec(host,legacy,args,2,&out))return out;
    }
    return field==2?0:UINT32_MAX;
}
static void patch_change(unsigned p,int on){
    unsigned i=LD32(p+8);
    if(!i||i>npatch)return;
    int *handle=&patches[i-1].handle;
    if(on && !*handle){
        if(host->patch_add(host,LD32(p),patches[i-1].data,LD32(p+4),ID,handle)){
            failed=1;host->log(host,3,host->last_error(host));return;
        }
    }else if(!on && *handle){host->patch_remove(host,*handle);*handle=0;}
    ST8(p+16,on);
}
#include "systems.inc"
static int service(const RmHostApi *api,void *user,Cpu *c){
    uint32_t a=c->r[0],b=c->r[1],d=c->r[2],e=c->r[3],ret=0;
    unsigned op=(unsigned)(uintptr_t)user;
    switch(op){
    case svc_gu_native_menu_mod_at_v2:ret=lookup(a,b);break;
    case svc_forge_fs_mountSaveData:ret=mount_save();break;
    case svc_forge_fs_unmountSaveData:unmount_save();break;
    case svc_forge_singleton_getInstanceByName:{char key[512];ret=system_named(guest_str(a,key));break;}
    case svc_forge_mem_getMainTextAddr:ret=0x200000;break;
    case svc_forge_graphics_isMenuOpen:ret=menu_open;break;
    case svc_forge_hook_getContext:break; // no context hooks in these builds
    case svc_forge_hook_create:{
        copy_mem(a,0,24,1);
        uint32_t next=bind_arm(b,d);
        if(!next)failed=1;
        ST32(a,b);ST32(a+4,d);ST32(a+8,next);if(e)ST32(e,next);
        ret=a;break;
    }
    case svc_forge_patch_create:{
        unsigned slot=0;
        while(slot<npatch && patches[slot].ptr)slot++;
        copy_mem(a,0,20,1);ret=a;
        if(!e||e>64||slot==128||transfer(d,patches[slot].data,e,0)){failed=1;break;}
        patches[slot].ptr=a; if(slot==npatch)npatch++;
        ST32(a,b);ST32(a+4,e);ST32(a+8,slot+1);
        if(LD8(c->sp))patch_change(a,1);
        break;
    }
    case svc_forge_patch_enable:patch_change(a,1);break;
    case svc_forge_patch_destroy:{
        patch_change(a,0);unsigned slot=LD32(a+8);
        if(slot&&slot<=npatch)patches[slot-1].ptr=0;
        copy_mem(a,0,20,1);break;
    }
    case svc_forge_patch_disable:patch_change(a,0);break;
    default:ret=ui_service(op,c);break;
    }
    c->r[0]=ret;return RM_GUEST_RETURN;
}
#ifdef FT_WARDROBE_STATE
#include "../../free_transmog/wardrobe.inc"
#endif
static void frame_arm(const RmHostApi *api,void *user,const char *name,double dt){
    static int started;
    if(MONSTERS|NEED_SAVE)resolve_systems();
    if(!started){
        started=1;
        uint32_t arg=base_arm+sizeof image-80;
        if(api->guest_exec(api,base_arm+ENTRY_forge_onLoad,&arg,1,NULL)||
           (ENTRY_forge_onInit && api->guest_exec(api,base_arm+ENTRY_forge_onInit,NULL,0,NULL))||failed
#ifdef EXPECT_SHARPEN_ACTION
           ||used!=1||hooks[0].target!=0x4d6634||npatch!=2||
           !patches[0].handle||!patches[1].handle
#endif
#ifdef EXPECT_PALICO_TARGETS
           ||used!=4||npatch!=0||hooks[0].target!=0x2bb7a0||hooks[1].target!=0x2bbf98||
             hooks[2].target!=0x2c5b14||hooks[3].target!=0x2c6e14
#endif
           ){
            while(used)api->hook_remove(api,hooks[--used].handle);
            while(npatch){int h=patches[--npatch].handle;if(h)api->patch_remove(api,h);}
            api->log(api,3,ID " initialization failed");api->log(api,3,api->last_error(api));return;
        }
        ready=1;
#ifndef RISE_MOBILE_MEDICINE
        char msg[128];snprintf(msg,sizeof msg,ID " ready hooks=%u patches=%u",used,npatch);api->log(api,1,msg);
#endif
    }
#ifdef FT_WARDROBE_STATE
    if(ready)wardrobe_frame(api);
#endif
    if(MENU){
        static int count;
        if(++count==2){
            unsigned teleport=control("monster-teleport",2),bow=control("bow-spread",3);
            for(unsigned i=0;i<sizeof refs/sizeof refs[0];i++){
                if(!strcmp(refs[i].name,"gu_mod_control_teleport")&&teleport)ST32(base_arm+refs[i].off,teleport);
                if(!strcmp(refs[i].name,"gu_mod_control_bow")&&bow)ST32(base_arm+refs[i].off,bow);
            }
            char line[120];snprintf(line,sizeof line,"menu providers teleport=%d bow=%d palico=%d slowmo=%d settings=%d sharpen=%d",
                !!teleport,!!bow,!!control("palico-no-aggro",0),!!control("quest-slowmo",0),!!control("quest-slowmo",1),!!control("progressive-sharpen",0));
            api->log(api,1,line);
        }
    }
    if(ENTRY_forge_onUpdate&&ready){
        float seconds=(float)dt;uint32_t arg;memcpy(&arg,&seconds,4);
        if(api->guest_exec(api,base_arm+ENTRY_forge_onUpdate,&arg,1,NULL)){
            api->log(api,3,api->last_error(api));ready=0;
        }
#ifdef RISE_MOBILE_MEDICINE
        /* This module registers on the first update, after initialization. */
        static int reported;
        if(ready&&!reported){
            reported=1;
            char msg[128];
            snprintf(msg,sizeof msg,ID " first update hooks=%u patches=%u bind_failed=%d",used,npatch,failed);
            api->log(api,failed?3:1,msg);
        }
#endif
    }
}
typedef void (*HleFn)(void*);
static HleFn (*resolve)(const char *);
static unsigned (*reg_hle)(const char *,HleFn);
static unsigned (*find_symbol)(const char *);
static unsigned external(const char *name){
    if(!strncmp(name,"gu_mod_control_",15)){
        if(!strcmp(name,"gu_mod_control_teleport"))return control("monster-teleport",2);
        if(!strcmp(name,"gu_mod_control_bow"))return control("bow-spread",3);
        return 0;
    }
    if(!strncmp(name,"gu_native_menu_",15)){
#ifdef _WIN32
        if(GetModuleHandleA("gu_native_cheat_menu.dll"))return reg_hle(name,NULL);
#endif
        return bind_guest(service,(void*)(uintptr_t)svc_forge_hook_getContext,0);
    }
    HleFn fn=resolve(name);
    if(fn)return reg_hle(name,fn);
    return find_symbol(name);
}
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api){
    if(!api||api->version!=17||api->size!=992)return -1;
    bind_fn=(RmGuestCallbackAddFn)cb_export(api,"rm_native_guest_callback_add");
    arm=(RmCallArmFn)cb_export(api,"rm_native_call_arm");
    RmHudAddFn add=(RmHudAddFn)cb_export(api,"rm_native_hud_add");
    resolve=(void*)cb_export(api,"hle_lookup_impl");
    reg_hle=(void*)cb_export(api,"hle_register");
    find_symbol=(void*)cb_export(api,"loader_find_symbol");
    if(!arm||!bind_fn||!add||!resolve||!reg_hle||!find_symbol)return -1;
    uint32_t sig;
    if(api->guest_read_u32(api,0x194d838+0x2f8,&sig)||sig!=0x4ab670)return -1;
    host=api;
    base_arm=api->guest_alloc(api,sizeof image);
    if(!base_arm)return -1;
    for(unsigned i=0;reloc[i];i++){
        uint32_t word;
        memcpy(&word,image+reloc[i],4);word+=base_arm;memcpy(image+reloc[i],&word,4);
    }
    for(unsigned i=0;i<sizeof refs/sizeof refs[0];i++){
        unsigned op=refs[i].op;
        unsigned ptr=op?bind_guest(service,(void*)(uintptr_t)op,0):external(refs[i].name);
        if(!ptr&&strncmp(refs[i].name,"gu_mod_control_",15)){
            api->log(api,3,refs[i].name);return -1;
        }
        memcpy(image+refs[i].off,&ptr,4);
    }
#ifdef _WIN32
    if(MENU&&GetModuleHandleA("gu_native_cheat_menu.dll")){
        unsigned code[]={0xe51ff004,reg_hle("gu_native_menu_mod_at_v2",NULL)};
        memcpy(image+sizeof image-112,code,sizeof code);
        legacy=base_arm+sizeof image-112;
    }
#endif
    if(NEED_SAVE&&!setup_save(find_symbol))return -1;
    if(transfer(base_arm,image,sizeof image,1))return -1;
    if((ENTRY_forge_onImGuiRender|ENTRY_forge_onImGuiFreeRender)&&setup_hud(api,add))return -1;
    int h;
    if(MONSTERS|NEED_SAVE){
        if(api->hook_add_addr(api,0xa87810,RM_HOOK_BEFORE,0,track,NULL,0,&h)||
           api->hook_add_addr(api,0xa8784c,RM_HOOK_BEFORE,0,track,(void*)1,0,&h))return -1;
    }
    return api->event_add(api,"host.frame",0,frame_arm,NULL,&h);
}
RM_NATIVE_EXPORT void rmod_shutdown(void){
    ready=0;
    if(!host)return;

    if(viewport)host->guest_free(host,viewport);
    host=NULL;
}



