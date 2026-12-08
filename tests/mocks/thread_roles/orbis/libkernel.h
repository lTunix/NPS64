#include <stdint.h>
typedef struct FakeThread *OrbisPthread;
OrbisPthread scePthreadSelf(void);
int32_t scePthreadGetaffinity(OrbisPthread,uint64_t*);
int32_t scePthreadGetprio(OrbisPthread,int32_t*);
int32_t scePthreadSetprio(OrbisPthread,int32_t);
