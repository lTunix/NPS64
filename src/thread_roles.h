#ifndef NPS64_THREAD_ROLES_H
#define NPS64_THREAD_ROLES_H
/* FSELF cannot import unresolved weak application symbols. Keep the optional
 * callbacks compile-time null when the PS4 experiment is not linked. Native
 * test builds retain weak hooks for their existing mocks. */
#if defined(__ORBIS__) && !defined(NPS64_THREAD_PLACEMENT)
#define NPS64_THREAD_HOOK(name) static void (*const name)(void) __attribute__((unused)) = 0
#define NPS64_THREAD_ARG_HOOK(name) static void (*const name)(unsigned) __attribute__((unused)) = 0
#else
#define NPS64_THREAD_HOOK(name) extern void name(void) __attribute__((weak))
#define NPS64_THREAD_ARG_HOOK(name) extern void name(unsigned) __attribute__((weak))
#endif
NPS64_THREAD_HOOK(nps64_game_threads_enter);
NPS64_THREAD_HOOK(nps64_game_cpu_enter);
NPS64_THREAD_HOOK(nps64_game_threads_leave);
NPS64_THREAD_HOOK(nps64_rdp_thread_enter);
NPS64_THREAD_HOOK(nps64_background_compiler_enter);
NPS64_THREAD_ARG_HOOK(nps64_triangle_worker_enter);
#undef NPS64_THREAD_HOOK
#undef NPS64_THREAD_ARG_HOOK
#endif
