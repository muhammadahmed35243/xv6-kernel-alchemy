#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return wait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int n;

  argint(0, &n);
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}
extern uint64 syscall_count;
extern uint64 syscall_counts[];

uint64
sys_getsyscount(void)
{
  int n;
  argint(0, &n);              // read the 1st argument the program passed

  if(n == 0)
    return syscall_count;     // 0 means: give the total
  if(n < 0 || n >= 32)
    return -1;                // invalid number: reject it
  return syscall_counts[n];   // count for system call n
}

uint64
sys_setpriority(void)
{
  int pid, priority;
  argint(0, &pid);           // 1st argument (register a0)
  argint(1, &priority);      // 2nd argument (register a1)

  if(priority < 0 || priority > 20)
    return -1;               // never trust user input
  return setpriority(pid, priority);
}

uint64
sys_sem_open(void)
{
  int value;
  argint(0, &value);
  return sem_open(value);
}

uint64
sys_sem_wait(void)
{
  int id;
  argint(0, &id);
  return sem_wait(id);
}

uint64
sys_sem_post(void)
{
  int id;
  argint(0, &id);
  return sem_post(id);
}

uint64
sys_sem_close(void)
{
  int id;
  argint(0, &id);
  return sem_close(id);
}

uint64
sys_setlog(void)
{
  int on;
  argint(0, &on);
  lifecycle_log = on;
  return 0;
}

uint64
sys_setsched(void)
{
  int aging, inherit;
  argint(0, &aging);
  argint(1, &inherit);
  aging_enabled = aging;
  inherit_enabled = inherit;
  return 0;
}
