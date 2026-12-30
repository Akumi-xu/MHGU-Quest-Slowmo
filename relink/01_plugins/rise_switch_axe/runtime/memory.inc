// All copies go through the v17 checked accessors (4096 bytes per request).
static int transfer(uint32_t a,void *buf,unsigned n,int write){
    for(unsigned i=0;i<n;i+=4096){
        unsigned k=n-i>4096?4096:n-i;
        void *p=(unsigned char*)buf+i;
        if(write?host->guest_write_bytes(host,a+i,p,k):host->guest_read_bytes(host,a+i,p,k))return -1;
    }
    return 0;
}
static void copy_mem(uint32_t a,uint32_t b,unsigned n,int fill){
    unsigned char buf[4096];
    if(fill)memset(buf,b,n>4096?4096:n);
    for(unsigned i=0;i<n;i+=4096){
        unsigned k=n-i>4096?4096:n-i;
        if(!fill && transfer(b+i,buf,k,0))return;
        if(transfer(a+i,buf,k,1))return;
    }
}
static const char *guest_str(uint32_t a,char *buf){
    for(unsigned i=0;i<511;){
        unsigned k=64-((a+i)&63);
        if(k>511-i)k=511-i;
        if(transfer(a+i,buf+i,k,0))return "";
        if(memchr(buf+i,0,k))return buf;
        i+=k;
    }
    buf[511]=0;return buf;
}
static uint32_t LD32(uint32_t a){uint32_t x=0;host->guest_read_u32(host,a,&x);return x;}
static uint8_t LD8(uint32_t a){uint8_t x=0;transfer(a,&x,1,0);return x;}
static void ST32(uint32_t a,uint32_t x){host->guest_write_u32(host,a,x);}
static void ST8(uint32_t a,uint8_t x){transfer(a,&x,1,1);}
