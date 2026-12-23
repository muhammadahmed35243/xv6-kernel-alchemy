// Counting semaphores for user programs.
// Built from a spinlock (protects the value) plus sleep/wakeup (blocking).
#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "proc.h"

#define NSEM 16

struct sem {
  struct spinlock lock;   // protects used and value
  int used;               // 1 if this slot is in use
  int value;              // the semaphore's counter
} sems[NSEM];

void
seminit(void)
{
  for(int i = 0; i < NSEM; i++)
    initlock(&sems[i].lock, "sem");
}

// Create a semaphore with a starting value. Returns its id, or -1.
int
sem_open(int value)
{
  if(value < 0)
    return -1;
  for(int i = 0; i < NSEM; i++){
    acquire(&sems[i].lock);
    if(!sems[i].used){
      sems[i].used = 1;
      sems[i].value = value;
      release(&sems[i].lock);
      return i;
    }
    release(&sems[i].lock);
  }
  return -1;                      // no free semaphores
}

// P / down: wait until value > 0, then decrease it.
int
sem_wait(int id)
{
  if(id < 0 || id >= NSEM)
    return -1;
  struct sem *s = &sems[id];
  struct proc *p = myproc();

  acquire(&s->lock);
  if(!s->used){
    release(&s->lock);
    return -1;
  }
  while(s->value == 0){
    if(killed(p)){
      release(&s->lock);
      return -1;
    }
    sleep(s, &s->lock);           // block (no busy waiting); releases s->lock
  }
  s->value--;
  release(&s->lock);
  return 0;
}

// V / up: increase value and wake the best-priority waiter.
int
sem_post(int id)
{
  if(id < 0 || id >= NSEM)
    return -1;
  struct sem *s = &sems[id];

  acquire(&s->lock);
  if(!s->used){
    release(&s->lock);
    return -1;
  }
  s->value++;
  int woke = wakeup_best(s);
  if(woke >= 0)
    printf("[sem] pid %d posted sem %d, woke pid %d\n", myproc()->pid, id, woke);
  release(&s->lock);
  return 0;
}

// Free a semaphore.
int
sem_close(int id)
{
  if(id < 0 || id >= NSEM)
    return -1;
  acquire(&sems[id].lock);
  sems[id].used = 0;
  release(&sems[id].lock);
  return 0;
}
