#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  int before = getsyscount();

  for(int i = 0; i < 5; i++)
    getpid();

  int after = getsyscount();

  printf("System calls before: %d\n", before);
  printf("System calls after:  %d\n", after);
  printf("Difference: %d (5 getpid + 1 getsyscount)\n", after - before);
  exit(0);
}

