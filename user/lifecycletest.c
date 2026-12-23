#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  printf("--- child 1: fork, then exec echo ---\n");
  if(fork() == 0){
    char *argv[] = { "echo", "hello from child 1", 0 };
    exec("echo", argv);
    exit(1);                 // only reached if exec fails
  }
  wait(0);

  printf("--- child 2: fork, then exit with status 7 ---\n");
  if(fork() == 0)
    exit(7);
  int status;
  wait(&status);
  printf("parent got child 2's status: %d\n", status);

  exit(0);
}
