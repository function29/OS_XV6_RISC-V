#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/sysinfo.h"
#include "user/user.h"

// Allocate in BSS to prevent 4KB stack overflow in user space
static struct sysinfo g_info;
static struct sysinfo c_info;

static char *type_names[] = {
  [0] "NONE",
  [1] "PIPE",
  [2] "INODE",
  [3] "DEVICE"
};

static char *state_names[] = {
  [0] "UNUSED",
  [1] "USED",
  [2] "SLEEPING",
  [3] "RUNNABLE",
  [4] "RUNNING",
  [5] "ZOMBIE"
};

void
print_spaces(int count)
{
  for(int i = 0; i < count; i++) {
    printf(" ");
  }
}

void
print_pad_int(int val, int width)
{
  int temp = val;
  int digits = 0;
  if(temp == 0) {
    digits = 1;
  } else {
    if(temp < 0) { digits++; temp = -temp; }
    while(temp > 0) { digits++; temp /= 10; }
  }
  print_spaces(width - digits);
  printf("%d", val);
}

void
print_pad_str(const char *s, int width)
{
  int len = strlen(s);
  printf("%s", s);
  if(width > len)
    print_spaces(width - len);
}

void
print_sysinfo(struct sysinfo *info, const char *title)
{
  printf("\n======================================================================\n");
  printf("  SYSINFO REPORT: %s\n", title);
  printf("======================================================================\n");
  printf("\n[0] FREE PHYSICAL MEMORY: %lu bytes (%lu pages)\n", info->freemem, info->freemem / PGSIZE);

  printf("\n[1] OPEN FILES IN SYSTEM (Total: %d)\n", info->num_files);
  printf("Idx | Type    | Mode | Ref | Referencing Process PIDs\n");
  printf("----+---------+------+-----+-----------------------------------------\n");
  for(int i = 0; i < info->num_files; i++) {
    struct file_info *f = &info->files[i];
    char mode_str[4];
    if(f->readable && f->writable)
      strcpy(mode_str, "RW");
    else if(f->readable)
      strcpy(mode_str, "R");
    else if(f->writable)
      strcpy(mode_str, "W");
    else
      strcpy(mode_str, "--");

    char *tname = (f->type >= 0 && f->type <= 3) ? type_names[f->type] : "UNKNOWN";
    print_pad_int(f->index, 3);
    printf(" | ");
    print_pad_str(tname, 7);
    printf(" | ");
    print_pad_str(mode_str, 4);
    printf(" | ");
    print_pad_int(f->ref, 3);
    printf(" | [");
    for(int j = 0; j < f->num_pids; j++) {
      printf("%d%s", f->pids[j], (j + 1 < f->num_pids) ? ", " : "");
    }
    printf("]\n");
  }

  printf("\n[2] ACTIVE PROCESSES IN SYSTEM (Total: %d)\n", info->num_procs);
  printf("PID | State    | PPID | SchedCnt | Open FDs (fd -> file_index)\n");
  printf("----+----------+------+----------+--------------------------------------\n");
  for(int i = 0; i < info->num_procs; i++) {
    struct proc_info *p = &info->procs[i];
    char *sname = (p->state >= 0 && p->state <= 5) ? state_names[p->state] : "UNKNOWN";
    print_pad_int(p->pid, 3);
    printf(" | ");
    print_pad_str(sname, 8);
    printf(" | ");
    print_pad_int(p->parent_pid, 4);
    printf(" | ");
    print_pad_int(p->num_sched, 8);
    printf(" | ");
    if(p->num_open_files == 0) {
      printf("(none)");
    } else {
      for(int j = 0; j < p->num_open_files; j++) {
        printf("%d(#%d) ", p->open_fds[j], p->file_indices[j]);
      }
    }
    printf("\n");
  }
  printf("======================================================================\n");
}

void
test_error_handling(void)
{
  printf("\n>>> TEST 1: Error Handling (Invalid Pointer)...\n");
  if(sysinfo(0) >= 0) {
    printf("FAILED: sysinfo(0) should return error!\n");
    exit(1);
  }
  if(sysinfo((struct sysinfo *)0xeaeb0b5b00002f5e) >= 0) {
    printf("FAILED: sysinfo(bad_ptr) should return error!\n");
    exit(1);
  }
  printf("PASSED: sysinfo correctly returned error for invalid pointers.\n");
}

void
test_baseline(void)
{
  printf("\n>>> TEST 2: Baseline System State...\n");
  if(sysinfo(&g_info) < 0) {
    printf("FAILED: sysinfo failed\n");
    exit(1);
  }
  if(g_info.num_procs < 2) {
    printf("FAILED: expected at least 2 active processes, got %d\n", g_info.num_procs);
    exit(1);
  }
  if(g_info.num_files < 1) {
    printf("FAILED: expected at least 1 open file (console), got %d\n", g_info.num_files);
    exit(1);
  }
  print_sysinfo(&g_info, "Initial Baseline State");
  printf("PASSED: Baseline inspection successful.\n");
}

void
test_file_operations(void)
{
  printf("\n>>> TEST 3: File Open Operations (O_RDONLY & O_CREATE|O_RDWR)...\n");
  if(sysinfo(&g_info) < 0) exit(1);
  int initial_files = g_info.num_files;
  int my_pid = getpid();

  int fd1 = open("README", O_RDONLY);
  if(fd1 < 0) {
    printf("FAILED: cannot open README\n");
    exit(1);
  }

  int fd2 = open("sysinfo_temp.txt", O_CREATE | O_RDWR);
  if(fd2 < 0) {
    printf("FAILED: cannot create sysinfo_temp.txt\n");
    exit(1);
  }

  if(sysinfo(&g_info) < 0) exit(1);
  if(g_info.num_files != initial_files + 2) {
    printf("FAILED: expected %d open files, got %d\n", initial_files + 2, g_info.num_files);
    exit(1);
  }

  int found_fd1 = 0, found_fd2 = 0;
  for(int i = 0; i < g_info.num_procs; i++) {
    if(g_info.procs[i].pid == my_pid) {
      for(int j = 0; j < g_info.procs[i].num_open_files; j++) {
        if(g_info.procs[i].open_fds[j] == fd1) found_fd1 = 1;
        if(g_info.procs[i].open_fds[j] == fd2) found_fd2 = 1;
      }
    }
  }
  if(!found_fd1 || !found_fd2) {
    printf("FAILED: newly opened fds not found in process's open file list\n");
    exit(1);
  }

  print_sysinfo(&g_info, "After Opening README and Creating sysinfo_temp.txt");
  printf("PASSED: File open tracking verified.\n");

  printf("\n>>> TEST 4: File Descriptor Duplication (dup)...\n");
  int fd_dup = dup(fd1);
  if(fd_dup < 0) {
    printf("FAILED: dup(fd1) failed\n");
    exit(1);
  }

  if(sysinfo(&g_info) < 0) exit(1);
  if(g_info.num_files != initial_files + 2) {
    printf("FAILED: dup increased num_files! Expected %d, got %d\n", initial_files + 2, g_info.num_files);
    exit(1);
  }

  int dup_ref = 0;
  for(int i = 0; i < g_info.num_procs; i++) {
    if(g_info.procs[i].pid == my_pid) {
      int idx1 = -1, idx_dup = -1;
      for(int j = 0; j < g_info.procs[i].num_open_files; j++) {
        if(g_info.procs[i].open_fds[j] == fd1) idx1 = g_info.procs[i].file_indices[j];
        if(g_info.procs[i].open_fds[j] == fd_dup) idx_dup = g_info.procs[i].file_indices[j];
      }
      if(idx1 != idx_dup || idx1 < 0) {
        printf("FAILED: dup did not point to same file table index! idx1=%d, idx_dup=%d\n", idx1, idx_dup);
        exit(1);
      }
      for(int k = 0; k < g_info.num_files; k++) {
        if(g_info.files[k].index == idx1) {
          dup_ref = g_info.files[k].ref;
        }
      }
    }
  }
  if(dup_ref < 2) {
    printf("FAILED: expected ref count >= 2 after dup, got %d\n", dup_ref);
    exit(1);
  }
  print_sysinfo(&g_info, "After dup(README) - Notice Same File Index & Ref Increased");
  printf("PASSED: dup() sharing and reference count verified.\n");

  close(fd1);
  close(fd2);
  close(fd_dup);
}

void
test_pipes(void)
{
  printf("\n>>> TEST 5: Pipe Creation...\n");
  if(sysinfo(&g_info) < 0) exit(1);
  int initial_files = g_info.num_files;

  int pfd[2];
  if(pipe(pfd) < 0) {
    printf("FAILED: pipe failed\n");
    exit(1);
  }

  if(sysinfo(&g_info) < 0) exit(1);
  if(g_info.num_files != initial_files + 2) {
    printf("FAILED: expected pipe to create 2 files, got diff %d\n", g_info.num_files - initial_files);
    exit(1);
  }

  print_sysinfo(&g_info, "After pipe() - Notice Two FD_PIPE (R and W)");
  printf("PASSED: Pipe file tracking verified.\n");

  close(pfd[0]);
  close(pfd[1]);
}

void
test_fork_and_process_sharing(void)
{
  printf("\n>>> TEST 6: Fork & Multi-Process File Sharing...\n");
  int fd = open("README", O_RDONLY);
  if(fd < 0) {
    printf("FAILED: cannot open README\n");
    exit(1);
  }

  int parent_pid = getpid();
  int pid = fork();
  if(pid < 0) {
    printf("FAILED: fork failed\n");
    exit(1);
  }

  if(pid == 0) {
    // Child process - using static c_info to avoid stack overflow
    if(sysinfo(&c_info) < 0) exit(1);

    int child_pid = getpid();
    int verified_ppid = 0;
    for(int i = 0; i < c_info.num_procs; i++) {
      if(c_info.procs[i].pid == child_pid) {
        if(c_info.procs[i].parent_pid == parent_pid) {
          verified_ppid = 1;
        }
      }
    }
    if(!verified_ppid) {
      printf("CHILD FAILED: parent_pid not matching in child sysinfo!\n");
      exit(1);
    }

    int verified_both_pids = 0;
    for(int i = 0; i < c_info.num_files; i++) {
      int has_parent = 0, has_child = 0;
      for(int j = 0; j < c_info.files[i].num_pids; j++) {
        if(c_info.files[i].pids[j] == parent_pid) has_parent = 1;
        if(c_info.files[i].pids[j] == child_pid) has_child = 1;
      }
      if(has_parent && has_child) {
        verified_both_pids = 1;
        break;
      }
    }
    if(!verified_both_pids) {
      printf("CHILD FAILED: both parent and child PIDs not found in shared file ref list!\n");
      exit(1);
    }

    print_sysinfo(&c_info, "Child Process View (Shared README between Parent & Child)");
    close(fd);
    exit(0);
  }

  int status;
  wait(&status);
  close(fd);
  if(status != 0) {
    printf("FAILED: child failed with status %d\n", status);
    exit(1);
  }
  printf("PASSED: Fork inheritance and multi-process file sharing verified.\n");
}

void
test_scheduling_events(void)
{
  printf("\n>>> TEST 7: Process Scheduling Events Tracking (num_sched)...\n");
  int pid = fork();
  if(pid < 0) {
    printf("FAILED: fork failed\n");
    exit(1);
  }

  if(pid == 0) {
    for(int i = 0; i < 5; i++) {
      sleep(1);
    }
    exit(0);
  }

  sleep(2);
  if(sysinfo(&g_info) < 0) exit(1);
  int sched_events = 0;
  for(int i = 0; i < g_info.num_procs; i++) {
    if(g_info.procs[i].pid == pid) {
      sched_events = g_info.procs[i].num_sched;
    }
  }

  int status;
  wait(&status);
  printf("Child (PID %d) recorded %d scheduling events during execution.\n", pid, sched_events);
  if(sched_events <= 0) {
    printf("FAILED: num_sched should be > 0 for running child!\n");
    exit(1);
  }
  printf("PASSED: Scheduling events properly incremented and tracked.\n");
}

void
test_freemem()
{
  printf("\n>>> TEST 8: Free Memory Tracking (freemem)...\n");
  if(sysinfo(&g_info) < 0) {
    printf("FAILED: sysinfo failed\n");
    exit(1);
  }
  uint64 free_before = g_info.freemem;
  if(free_before == 0 || (free_before % PGSIZE) != 0) {
    printf("FAILED: invalid freemem %lu\n", free_before);
    exit(1);
  }

  int npages = 10;
  char *p = sbrk(npages * PGSIZE);
  if(p == (char*)-1) {
    printf("FAILED: sbrk allocate failed\n");
    exit(1);
  }

  if(sysinfo(&g_info) < 0) exit(1);
  uint64 free_after_alloc = g_info.freemem;
  printf("freemem before sbrk(+10 pages): %lu, after: %lu (diff: %lu bytes)\n",
         free_before, free_after_alloc, free_before - free_after_alloc);
  if(free_before - free_after_alloc < (uint64)npages * PGSIZE) {
    printf("FAILED: freemem did not decrease by at least %d bytes\n", npages * PGSIZE);
    exit(1);
  }

  if(sbrk(-npages * PGSIZE) == (char*)-1) {
    printf("FAILED: sbrk deallocate failed\n");
    exit(1);
  }

  if(sysinfo(&g_info) < 0) exit(1);
  uint64 free_after_free = g_info.freemem;
  printf("freemem after sbrk(-10 pages): %lu\n", free_after_free);
  if(free_after_free != free_before) {
    printf("FAILED: freemem did not return to %lu (got %lu)\n", free_before, free_after_free);
    exit(1);
  }
  printf("PASSED: Free memory properly tracked across allocation and deallocation.\n");
}

int
main(int argc, char *argv[])
{
  printf("======================================================================\n");
  printf("           PROJECT 2: MEMORY & SYSINFO TEST SUITE                     \n");
  printf("                    SYSTEM CALL: sysinfo()                            \n");
  printf("======================================================================\n");

  test_error_handling();
  test_baseline();
  test_file_operations();
  test_pipes();
  test_fork_and_process_sharing();
  test_scheduling_events();
  test_freemem();

  printf("\n======================================================================\n");
  printf("   ALL 8 TEST SUITES PASSED SUCCESSFULLY! FULL SPECIFICATION MET!   \n");
  printf("======================================================================\n");
  exit(0);
}
