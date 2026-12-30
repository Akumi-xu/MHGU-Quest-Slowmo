// Guest draw commands use the softfp AAPCS. The native HUD uses screen pixels.
static const RmHudFrame *hud;
static uint32_t viewport;
static float as_f(uint32_t u){float f;memcpy(&f,&u,4);return f;}
static const char *span(uint32_t a,uint32_t end,char buf[512]){
    if(!a)return "";
    if(!end)return guest_str(a,buf);
    unsigned n=end>=a && end-a<512 ? end-a:0;
    if(transfer(a,buf,n,0))n=0;buf[n]=0;return buf;
}

#define U(n) ((n)<4?c->r[n]:LD32(c->sp+4*((n)-4)))
#define F(n) as_f(U(n))
#define COL(n) __builtin_bswap32(U(n))
static uint32_t ui_service(unsigned op,Cpu *c){
    uint32_t a=U(0),b=U(1);
    char buf[512];
    switch(op){
    case svc_igCollapsingHeader_TreeNodeFlags:return 1;
    case svc_igSliderFloat:{
        float v=as_f(LD32(b)),n=host->ui_slider(host,guest_str(a,buf),v,F(2),F(3),0.01);
        transfer(b,&n,4,1);return n!=v;}
    case svc_igSeparator:host->ui_text(host," ");return 0;
    case svc_igSameLine:return 0;
    case svc_igTextUnformatted:host->ui_text(host,span(a,b,buf));return 0;
    case svc_igCheckbox:{
        int value=LD8(b)!=0,next=host->ui_checkbox(host,guest_str(a,buf),value);
        ST8(b,next!=0);return next!=value;
    }
    case svc_igButton:return host->ui_button(host,guest_str(a,buf));
    case svc_igRadioButton_Bool:return host->ui_checkbox(host,guest_str(a,buf),b)!=b;
    }
    if(!hud)return 0;
    switch(op){
    case svc_igGetMainViewport:return viewport;
    case svc_igGetForegroundDrawList_Nil:case svc_igGetFont:return 1;
    case svc_ImDrawList_AddRectFilled:hud->rect(F(1),F(2),F(3),F(4),COL(5),F(6));break;
    case svc_ImDrawList_AddCircleFilled:hud->circle(F(1),F(2),F(3),COL(4));break;
    case svc_ImDrawList_AddTriangleFilled:hud->triangle(F(1),F(2),F(3),F(4),F(5),F(6),COL(7));break;
    case svc_ImDrawList_AddText_Vec2:hud->text(F(1),F(2),18,COL(3),span(U(4),U(5),buf));break;
    case svc_ImDrawList_AddText_FontPtr:hud->text(F(3),F(4),F(2),COL(5),span(U(6),U(7),buf));break;
    }
    return 0;
}
static void draw_cb(const RmHostApi *api,void *user,const RmHudFrame *frame){
    if(!ready)return;
    menu_open=frame->menu_open;
    if(!ENTRY_forge_onImGuiFreeRender)return;
    hud=frame;
    api->guest_write_bytes(api,viewport+16,&frame->width,8);
    if(api->guest_exec(api,base_arm+ENTRY_forge_onImGuiFreeRender,NULL,0,NULL)){
        static int once;if(!once++)api->log(api,3,api->last_error(api));
    }
    hud=NULL;
}
static int panel;
static void editor(const RmHostApi *api,void *user){
    api->guest_exec(api,base_arm+ENTRY_forge_onImGuiRender,NULL,0,NULL);
}
static void open_editor(const RmHostApi *api,void *user){
    if(panel)api->ui_panel_remove(api,panel);
    api->ui_panel_add(api,ID,editor,NULL,&panel);
}
static int setup_hud(const RmHostApi *api,RmHudAddFn add){
    RmHudSpec spec={sizeof spec,1,draw_cb,NULL};
    int h;
    viewport=api->guest_alloc(api,24);
    if(!viewport || !add || add(api,&spec,&h))return -1;
    if(!ENTRY_forge_onImGuiRender)return 0;
    return api->setting_action(api,"options","mods",ID,"Settings",open_editor,NULL)<1?-1:0;
}

