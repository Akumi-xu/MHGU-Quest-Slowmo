// Guest addresses are never native pointers. Keep allocation metadata outside the ARM image.
typedef struct Block { unsigned addr,size; struct Block *next; } Block;
static Block *blocks;
static unsigned resize_guest(unsigned old,unsigned n){
    Block **link=&blocks;
    while(*link&&(*link)->addr!=old)link=&(*link)->next;
    Block *prev=*link;
    if(old&&!prev)return 0;
    unsigned p=0;
    if(n){
        p=host->guest_alloc(host,n);
        if(!p)return 0;
        if(prev)copy_mem(p,old,n<prev->size?n:prev->size,0);
        else {
            prev=calloc(1,sizeof *prev);
            if(!prev){host->guest_free(host,p);return 0;}
            *link=prev;
        }
        prev->addr=p;prev->size=n;
    }else if(prev){*link=prev->next;free(prev);}
    if(old)host->guest_free(host,old);
    return p;
}
// RM save_* starts one level above GU's savedata:/ mount.
#define SAVE_SLOT "save_0/"
#define MEDAL_FILE "guild_medal_v1.bin"
static int exists_guest(unsigned path){
    char buf[512];
    const char *s=guest_str(path,buf);
    if(!strncmp(s,"savedata:/",10)){
        char path_in_slot[sizeof buf+sizeof SAVE_SLOT];
        snprintf(path_in_slot,sizeof path_in_slot,SAVE_SLOT "%s",s+10);
        return host->save_exists(host,path_in_slot);
    }
    return host->romfs_exists(host,s);
}
// These images only probe RomFS files and read/write one medal settings record.
static unsigned open_guest(unsigned path,unsigned mode){
    char buf[512],m[512];
    const char *s=guest_str(path,buf);
    const char *access=guest_str(mode,m);
    if(!strcmp(s,"savedata:/" MEDAL_FILE)){
        if(!strcmp(access,"wb"))return 2;
        if(!strcmp(access,"rb")&&exists_guest(path))return 1;
    }
    if(!strncmp(s,"app:/",5)&&!strcmp(access,"rb")&&exists_guest(path))return 3;
    return 0;
}
static unsigned record_io(int write,unsigned p,unsigned size,unsigned count,unsigned file){
    if(!size||!count||count>4096/size||file!=(write?2u:1u))return 0;
    const char *key=SAVE_SLOT MEDAL_FILE;
    unsigned n=size*count;
    if(write){
        unsigned char data[4096];
        if(transfer(p,data,n,0)||host->save_write(host,key,data,n))return 0;
        return count;
    }
    void *data=NULL;int len=0;
    if(host->save_read(host,key,&data,&len,4096))return 0;
    if((unsigned)len<n)n=len;
    int err=transfer(p,data,n,1);
    host->asset_free(data);
    return err?0:n/size;
}
// AAPCS variadics for the integer/string formats used by the menu, quests and logs.
static unsigned format_guest(Cpu *c,unsigned fmt,unsigned arg,char out[1024]){
    char f[512],str[512];
    const char *s=guest_str(fmt,f);
    unsigned pos=0;
    while(*s&&pos<1023){
        if(*s!='%'){out[pos++]=*s++;continue;}
        ++s;
        if(*s=='%'){out[pos++]=*s++;continue;}
        int zero=*s=='0',width=0;
        while(*s>='0'&&*s<='9'){
            width=width*10+*s++-'0';
            if(width>128)return out[pos]=0,pos;
        }
        if(!*s)break;
        unsigned v=arg<4?c->r[arg]:LD32(c->sp+4*(arg-4));
        ++arg;
        int n;
        switch(*s++){
        case 's':n=snprintf(out+pos,1024-pos,"%s",v?guest_str(v,str):"");break;
        case 'd':case 'i':n=snprintf(out+pos,1024-pos,zero?"%0*d":"%*d",width,(int)v);break;
        case 'u':n=snprintf(out+pos,1024-pos,zero?"%0*u":"%*u",width,v);break;
        case 'x':n=snprintf(out+pos,1024-pos,zero?"%0*x":"%*x",width,v);break;
        case 'X':n=snprintf(out+pos,1024-pos,zero?"%0*X":"%*X",width,v);break;
        case 'c':n=snprintf(out+pos,1024-pos,"%c",v);break;
        default:out[pos++]='?';continue;
        }
        if(n<0)break;
        pos+=n>=1024-(int)pos?1023-pos:(unsigned)n;
    }
    out[pos]=0;return pos;
}
static unsigned runtime_service(unsigned op,Cpu *c){
    unsigned a=c->r[0],b=c->r[1],d=c->r[2],e=c->r[3];
    static const unsigned char pad[]={0,1,2,3,7,8,9,10,64,65,6,4,13,11,14,12};
    char line[1024];
    switch(op){
    case svc_forge_input_isDown:case svc_forge_input_isPressed:
        if(a>=sizeof pad)return 0;
        return (op==svc_forge_input_isDown?host->input_down:host->input_pressed)(host,0x2000+pad[a]);
    case svc_forge_input_getStickL:{
        float x=0,y=0,rx,ry;
        host->input_sticks(host,&x,&y,&rx,&ry);
        if(a)transfer(a,&x,4,1);
        if(b)transfer(b,&y,4,1);
        return 0;
    }
    case svc_forge_fs_getRomFsMountPoint:return base_arm+sizeof image-96;
    case svc_forge_fs_getSaveDataMountPoint:return savedata;
    case svc_forge_fs_fileExists:return exists_guest(a);
    case svc_forge_mem_getMainRodataAddr:return host->game_base(host)+0x13f2000;
    case svc_forge_log_getLevel:return 1;
    case svc_forge_log:
        if(a>=1&&a<=3){format_guest(c,b,2,line);host->log(host,a,line);}
        return 0;
    case svc_snprintf:{
        unsigned n=format_guest(c,d,3,line);
        if(b){unsigned k=n<b?n:b-1;line[k]=0;if(transfer(a,line,k+1,1))return UINT32_MAX;}
        return n;
    }
    case svc_malloc:return resize_guest(0,a);
    case svc_calloc:return b&&a<=UINT32_MAX/b?resize_guest(0,a*b):0;
    case svc_realloc:return resize_guest(a,b);
    case svc_free:return resize_guest(a,0);
    case svc_memcpy:case svc_memset:copy_mem(a,b,d,op==svc_memset);return a;
    case svc_fopen:return open_guest(a,b);
    case svc_fclose:return 0;
    case svc_fread:case svc_fwrite:return record_io(op==svc_fwrite,a,b,d,e);
    default:return ui_service(op,c);
    }
}
