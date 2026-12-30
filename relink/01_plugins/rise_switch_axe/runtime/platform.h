#pragma once
_Static_assert(sizeof(void *) == 8, "Requires a 64-bit native host");
_Static_assert(sizeof(RmHostApi) == 992 && RM_NATIVE_API_VERSION == 17, "Review SDK ABI before upgrading");
typedef void (*CbSymbol)(void);
static CbSymbol sa_optional(const RmHostApi *api, const char *name) {
#ifdef _WIN32
    CbSymbol fn = (CbSymbol)GetProcAddress(GetModuleHandleW(NULL), name);
#else
    // SDL may load libmain.so locally. Use the already-loaded library that
    // owns the host API, never a second runtime or a bundled host library.
    Dl_info info;
    void *handle = NULL;
    if (dladdr((const void *)api->log, &info) && info.dli_fname)
        handle = dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD);
    CbSymbol fn = (CbSymbol)dlsym(handle ? handle : RTLD_DEFAULT, name);
    if (handle) dlclose(handle);
#endif
    return fn;
}
static CbSymbol cb_export(const RmHostApi *api, const char *name) {
    CbSymbol fn=sa_optional(api,name);
    if (!fn) api->log(api, 3, name);
    return fn;
}
