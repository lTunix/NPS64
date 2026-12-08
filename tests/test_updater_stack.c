/* Regression wrapper: execute all update paths with only 64 KiB of stack,
 * while also requiring production to request its explicit HTTPS reserve.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <pthread.h>
#include <stddef.h>
extern int __real_pthread_create(pthread_t *,const pthread_attr_t *,void *(*)(void *),void *);
int __wrap_pthread_create(pthread_t *thread,const pthread_attr_t *attr,void *(*entry)(void *),void *arg) {
    size_t requested=0;
    assert(attr && !pthread_attr_getstacksize(attr,&requested) && requested>=1024u*1024u);
    pthread_attr_t small;
    assert(!pthread_attr_init(&small));
    assert(!pthread_attr_setstacksize(&small,64u*1024u));
    int result=__real_pthread_create(thread,&small,entry,arg);
    assert(!pthread_attr_destroy(&small));
    return result;
}
