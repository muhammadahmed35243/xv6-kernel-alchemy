#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define WORK 100000000

int
main(void)
{
  setsched(0, 1);                  // pure priority for this demo (aging off)
  int prios[3] = { 15, 10, 1 };   // created low-priority first on purpose
  int gun[2];
  pipe(gun);                       // "starting gun" for all children

  for(int i = 0; i < 3; i++){
    if(fork() == 0){
      setpriority(getpid(), prios[i]);
      char go;
      read(gun[0], &go, 1);        // sleep here until the parent fires

      volatile uint64 x = 0;       // heavy CPU work
      for(uint64 j = 0; j < WORK; j++)
        x += j;

      printf(">>> priority %d (pid %d) finished at tick %d\n",
             prios[i], getpid(), uptime());
      exit(0);
    }
  }

  sleep(5);                        // let every child reach the read()
  write(gun[1], "GGG", 3);         // fire: all 3 children become RUNNABLE
  for(int i = 0; i < 3; i++)
    wait(0);
  setsched(1, 1);                  // turn aging back on
  printf("all children done\n");
  exit(0);
}
