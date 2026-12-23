#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/syscall.h"
#include "user/user.h"

void
delay(void)
{
  volatile int x = 0;
  for(int i = 0; i < 2000000; i++)
    x++;
}

// Print 20 copies of c, one write() each, slowly,
// so other processes get many chances to cut in.
void
slowline(char c)
{
  char buf[1] = { c };
  for(int i = 0; i < 20; i++){
    write(1, buf, 1);
    delay();
  }
  write(1, "\n", 1);
}

// Demo 1: 3 processes print at once, without and with a mutex.
void
demo_mutex(int use_mutex)
{
  int m = sem_open(1);                 // a mutex = semaphore starting at 1
  for(int i = 0; i < 3; i++){
    if(fork() == 0){
      if(use_mutex) sem_wait(m);       // enter critical section
      slowline('A' + i);
      if(use_mutex) sem_post(m);       // leave critical section
      exit(0);
    }
  }
  for(int i = 0; i < 3; i++)
    wait(0);
  sem_close(m);
}

// Demo 2: a semaphore starting at 0 forces an order.
void
demo_order(void)
{
  int s = sem_open(0);
  if(fork() == 0){
    sem_wait(s);                       // blocks until the parent posts
    printf("child : I always run SECOND\n");
    exit(0);
  }
  sleep(10);                           // give the child every chance to go first
  printf("parent: I always run FIRST\n");
  sem_post(s);
  wait(0);
  sem_close(s);
}

// Demo 3: counting semaphore lets at most 2 workers in at once.
void
demo_counting(void)
{
  int s = sem_open(2);
  for(int i = 0; i < 5; i++){
    if(fork() == 0){
      char in[]  = "worker 0 ENTERS\n";
      char out[] = "worker 0 leaves\n";
      in[7] += i;
      out[7] += i;
      sem_wait(s);
      write(1, in, sizeof(in) - 1);
      for(int k = 0; k < 15; k++)
        delay();
      write(1, out, sizeof(out) - 1);
      sem_post(s);
      exit(0);
    }
  }
  for(int i = 0; i < 5; i++)
    wait(0);
  sem_close(s);
}

// Demo 4: the best-priority waiter gets the lock first.
void
demo_priority(void)
{
  int m = sem_open(1);
  int prios[3] = { 15, 10, 1 };        // created worst-first on purpose
  sem_wait(m);                         // parent takes the lock first
  for(int i = 0; i < 3; i++){
    if(fork() == 0){
      setpriority(getpid(), prios[i]);
      sem_wait(m);                     // all three block here
      printf("priority %d (pid %d) got the lock\n", prios[i], getpid());
      sem_post(m);
      exit(0);
    }
  }
  sleep(10);                           // make sure all three are waiting
  printf("parent releases the lock...\n");
  sem_post(m);
  for(int i = 0; i < 3; i++)
    wait(0);
  sem_close(m);
}

int
main(void)
{
  setlog(0);                           // hide task-10 logs during the demos

  printf("===== Demo 1a: NO mutex (race condition) =====\n");
  demo_mutex(0);
  printf("\n===== Demo 1b: WITH mutex =====\n");
  demo_mutex(1);
  printf("\n===== Demo 2: ordering (semaphore starts at 0) =====\n");
  demo_order();
  printf("\n===== Demo 3: counting semaphore (max 2 inside) =====\n");
  demo_counting();
  printf("\n===== Demo 4: priority-aware wakeup =====\n");
  demo_priority();

  printf("\n===== Counted by getsyscount (task 8) =====\n");
  printf("sem_wait: %d calls, sem_post: %d calls\n",
         getsyscount(SYS_sem_wait), getsyscount(SYS_sem_post));

  setlog(1);
  exit(0);
}
