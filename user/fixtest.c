#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

void
work(uint64 n)
{
  volatile uint64 x = 0;
  for(uint64 i = 0; i < n; i++)
    x += i;
}

// Problem 1: a long high-priority HOG vs a short low-priority job.
void
starvation(int aging)
{
  setsched(aging, 0);
  int t0 = uptime();
  if(fork() == 0){
    setpriority(getpid(), 1);            // HOG: very important, runs 300 ticks
    while(uptime() < t0 + 300)
      work(100000);
    printf("  HOG (priority 1)  finished at +%d ticks\n", uptime() - t0);
    exit(0);
  }
  sleep(2);
  if(fork() == 0){
    setpriority(getpid(), 15);           // LOW: unimportant, needs only ~4 ticks
    work(50000000);
    printf("  LOW (priority 15) finished at +%d ticks\n", uptime() - t0);
    exit(0);
  }
  wait(0);
  wait(0);
}

// Problem 2: L holds a lock that H needs, while M hogs the CPU.
void
inversion(int inherit)
{
  setsched(0, inherit);                  // aging off: only inheritance matters here
  int m = sem_open(1);
  int t0 = uptime();
  if(fork() == 0){
    setpriority(getpid(), 15);           // L: low priority, takes the lock
    sem_wait(m);
    printf("  L (priority 15) took the lock\n");
    work(150000000);                     // long critical section
    printf("  L releases the lock at +%d\n", uptime() - t0);
    sem_post(m);
    exit(0);
  }
  sleep(2);                              // let L take the lock
  if(fork() == 0){
    setpriority(getpid(), 1);            // H: high priority, needs the lock
    printf("  H (priority 1) wants the lock\n");
    sem_wait(m);
    printf("  H got the lock at +%d   <-- the important number\n", uptime() - t0);
    sem_post(m);
    exit(0);
  }
  sleep(2);                              // let H block on the lock
  if(fork() == 0){
    setpriority(getpid(), 5);            // M: medium priority, CPU hog, no lock
    work(300000000);
    printf("  M (priority 5) finished at +%d\n", uptime() - t0);
    exit(0);
  }
  wait(0);
  wait(0);
  wait(0);
  sem_close(m);
}

int
main(void)
{
  setlog(0);                             // hide fork/exec/exit/wait logs
  setpriority(getpid(), 0);              // this program always gets to run first

  printf("===== Problem 1: STARVATION =====\n");
  printf("-- aging OFF --\n");
  starvation(0);
  printf("-- aging ON --\n");
  starvation(1);

  printf("\n===== Problem 2: PRIORITY INVERSION =====\n");
  printf("-- inheritance OFF --\n");
  inversion(0);
  printf("-- inheritance ON --\n");
  inversion(1);

  setsched(1, 1);                        // leave both fixes on
  setlog(1);
  exit(0);
}
