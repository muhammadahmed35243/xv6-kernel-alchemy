#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// Runs every project test program, one after another.
char *tests[] = { "syscounttest", "prioritytest", "lifecycletest", "schedtest", "semtest", "fixtest" };

int
main(void)
{
  for(int i = 0; i < 6; i++){
    printf("\n========== %s ==========\n", tests[i]);
    int pid = fork();
    if(pid == 0){
      char *argv[] = { tests[i], 0 };
      exec(tests[i], argv);
      printf("exec %s failed\n", tests[i]);
      exit(1);
    }
    int status;
    wait(&status);
    printf("========== %s: %s ==========\n", tests[i],
           status == 0 ? "PASSED" : "FAILED");
  }
  exit(0);
}
