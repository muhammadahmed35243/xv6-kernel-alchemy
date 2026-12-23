#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/syscall.h"
#include "user/user.h"

int
main(void)
{
  // Test 1: total vs. getpid count around 5 getpid() calls
  int total1 = getsyscount(0);
  int pid1   = getsyscount(SYS_getpid);

  for(int i = 0; i < 5; i++)
    getpid();

  int total2 = getsyscount(0);
  int pid2   = getsyscount(SYS_getpid);

  printf("Total : before %d, after %d, difference %d\n",
         total1, total2, total2 - total1);
  printf("getpid: before %d, after %d, difference %d\n",
         pid1, pid2, pid2 - pid1);

  // Test 2: count of each system call since boot
  printf("\nCalls since boot:\n");
  printf("  fork   = %d\n", getsyscount(SYS_fork));
  printf("  exec   = %d\n", getsyscount(SYS_exec));
  printf("  read   = %d\n", getsyscount(SYS_read));
  printf("  write  = %d\n", getsyscount(SYS_write));
  printf("  getpid = %d\n", getsyscount(SYS_getpid));

  // Test 3: invalid input must be rejected
  printf("\nInvalid number 99 returns: %d\n", getsyscount(99));
  exit(0);
}
