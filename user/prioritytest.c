#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  int pid = getpid();

  // Test 1: change my own priority
  int old = setpriority(pid, 3);
  printf("My pid is %d. Old priority %d, new priority 3\n", pid, old);

  // Test 2: a child inherits the parent's priority
  int child = fork();
  if(child == 0){
    int c_old = setpriority(getpid(), 15);
    printf("Child %d inherited priority %d, changed it to 15\n", getpid(), c_old);
    exit(0);
  }
  wait(0);

  // Test 3: bad inputs must be rejected
  printf("Invalid priority 50 returns: %d\n", setpriority(pid, 50));
  printf("Unknown pid 999 returns: %d\n", setpriority(999, 5));
  exit(0);
}
