/* RetroBuddy: built into the core so that unloading it also runs its own tidy-up, as a normal compiler's start-up files would arrange.
   Without this the tidy-up is left until the whole program closes, by when the core is gone. */
#ifndef _WIN32
extern void __cxa_finalize(void*); extern void* __dso_handle __attribute__((visibility("hidden")));
__attribute__((destructor)) static void tidy(void) { __cxa_finalize(&__dso_handle); }
#endif
