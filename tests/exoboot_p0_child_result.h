/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_CHILD_RESULT_H
#define EXOBOOT_P0_CHILD_RESULT_H
#include <errno.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
enum p0_child_kind {
    P0_CHILD_UNKNOWN, P0_CHILD_OK, P0_CHILD_FAILED, P0_CHILD_MEMORY,
    P0_CHILD_INSTRUCTION, P0_CHILD_ARITHMETIC, P0_CHILD_TIMEOUT,
    P0_CHILD_OTHER_SIGNAL
};
struct p0_child_result { enum p0_child_kind kind; int detail; };
/* Hosted process observations only, not CPU exception syndrome or
 * recovery evidence. A signal is not a successful guest receipt. */
static inline struct p0_child_result p0_child_decode(int status){
    if(WIFEXITED(status)){
        int code=WEXITSTATUS(status);
        return (struct p0_child_result){code?P0_CHILD_FAILED:P0_CHILD_OK,code};
    }
    if(WIFSIGNALED(status)){
        int sig=WTERMSIG(status);
        enum p0_child_kind kind=P0_CHILD_OTHER_SIGNAL;
        switch(sig){
        case SIGSEGV:case SIGBUS:kind=P0_CHILD_MEMORY;break;
        case SIGILL:kind=P0_CHILD_INSTRUCTION;break;
        case SIGFPE:kind=P0_CHILD_ARITHMETIC;break;
        case SIGALRM:kind=P0_CHILD_TIMEOUT;break;
        }
        return (struct p0_child_result){kind,sig};
    }
    return (struct p0_child_result){P0_CHILD_UNKNOWN,0};
}
static inline struct p0_child_result p0_child_wait(pid_t pid){
    if(pid<=0)return (struct p0_child_result){P0_CHILD_UNKNOWN,0};
    int status=0;pid_t got;
    do {got=waitpid(pid,&status,0);}while(got<0&&errno==EINTR);
    if(got!=pid)return (struct p0_child_result){P0_CHILD_UNKNOWN,0};
    return p0_child_decode(status);
}
/* Set up a disposable single-thread child, not a process-wide policy. */
static inline int p0_child_init(unsigned seconds){
    const int signals[]={SIGSEGV,SIGBUS,SIGILL,SIGFPE,SIGALRM,SIGTERM};
    struct rlimit limit={0,0};
    if(!seconds||setrlimit(RLIMIT_CORE,&limit))return 0;
    struct sigaction sa={0};
    sa.sa_handler=SIG_DFL;
    sigset_t set;
    if(sigemptyset(&sa.sa_mask)||sigemptyset(&set))return 0;
    for(unsigned i=0;i<sizeof signals/sizeof signals[0];i++){
        if(sigaction(signals[i],&sa,0)||sigaddset(&set,signals[i]))return 0;
    }
    if(sigprocmask(SIG_UNBLOCK,&set,0))return 0;
    alarm(seconds);return 1;
}
#endif
