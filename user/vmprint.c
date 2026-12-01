#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if(argc < 2) {
    fprintf(2, "usage: vmprint <program> [args...]\n");
    exit(1);
  }

  int pid = fork();
  if(pid < 0) {
    fprintf(2, "vmprint: fork failed\n");
    exit(1);
  }
  if(pid == 0) {
    execprint(argv[1], &argv[1]);
    fprintf(2, "vmprint: execprint %s failed\n", argv[1]);
    exit(1);
  }
  wait(0);
  exit(0);
}

