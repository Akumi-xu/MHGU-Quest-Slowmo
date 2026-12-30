// Match cSystem instances after construction, including with zero NRO plugins.
static unsigned pending[1024],np,enemy,festa,save;
static unsigned system_named(const char *s){
    return !strcmp(s,"sEnemy")?enemy:!strcmp(s,"sFestaUnit")?festa:0;
}
static void track(RmCallHandle *call,const RmHostApi *api,void *remove){
    unsigned obj;
    if(api->call_arg(api,call,0,&obj)||!obj)return;
    if(!remove){if(np<1024)pending[np++]=obj;return;}
    if(save==obj)save=0;
    if(enemy==obj)enemy=0;
    if(festa==obj)festa=0;
    for(unsigned i=0;i<np;i++)if(pending[i]==obj)pending[i--]=pending[--np];
}
static void resolve_systems(void){
    while(np){
        unsigned obj=pending[--np],vt=LD32(obj);
        if(vt==0x193331c)enemy=obj;
        if(vt==0x1954d64)festa=obj;
        if(vt==0x19897f8)save=obj;
    }
}
static unsigned commit_fn,unmount_fn,lock_fn,unlock_fn,savedata,invoke;
static int setup_save(unsigned (*find)(const char*)){
    commit_fn=find("_ZN2nn2fs14CommitSaveDataEPKc");
    unmount_fn=find("_ZN2nn2fs7UnmountEPKc");
    lock_fn=find("_ZN2nn2os9LockMutexEPNS0_9MutexTypeE");
    unlock_fn=find("_ZN2nn2os11UnlockMutexEPNS0_9MutexTypeE");
    unsigned pos=sizeof image-112,branch=0xe12fff11; // bx r1
    memcpy(image+pos,&branch,4);
    memcpy(image+pos+4,"savedata",9);
    invoke=base_arm+pos;savedata=invoke+4;
    return commit_fn&&unmount_fn&&lock_fn&&unlock_fn;
}
static int sdk(unsigned fn,unsigned arg){
    unsigned args[]={arg,fn};
    return host->guest_exec(host,invoke,args,2,NULL);
}
static void unmount_save(void){
    if(!save||!LD32(save+0xf1c))return;
    if(sdk(commit_fn,savedata))return;
    int sync=LD8(0x232041c)||LD8(save+0x18);
    if(sync&&sdk(lock_fn,save+4))return;
    unsigned n=LD32(save+0xf1c);
    if(n){ST32(save+0xf1c,n-1);if(n==1)sdk(unmount_fn,savedata);}
    if(sync)sdk(unlock_fn,save+4);
}
static unsigned mount_save(void){
    unsigned status=1;
    if(!save||LD32(save)!=0x19897f8||host->guest_call(host,0xa78da0,&save,1,&status)){
        host->log(host,3,"sSavedata unavailable");return 0;
    }
    if(status){unmount_save();return 0;}
    return 1;
}
