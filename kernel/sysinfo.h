#ifndef _SYSINFO_H_
#define _SYSINFO_H_

#define MAX_SYSTEM_FILES 100
#define MAX_PROCESSES    64
#define MAX_REF_PIDS     16
#define MAX_PROC_FILES   16

// Information of an open file in the whole system
struct file_info {
  int index;                         // Index in ftable.file (0 .. NFILE-1)
  short type;                        // FD_NONE(0), FD_PIPE(1), FD_INODE(2), FD_DEVICE(3)
  char readable;                     // 1 if readable, 0 otherwise
  char writable;                     // 1 if writable, 0 otherwise
  int ref;                           // Reference count across whole system
  int num_pids;                      // Number of processes referencing this file
  int pids[MAX_REF_PIDS];            // List of PIDs referencing this open file
};

// Information of a process whose state is not UNUSED
struct proc_info {
  int pid;                           // Process ID
  int state;                         // UNUSED(0), USED(1), SLEEPING(2), RUNNABLE(3), RUNNING(4), ZOMBIE(5)
  int parent_pid;                    // PID of parent process (0 if none/init)
  int num_sched;                     // Number of scheduling events
  int num_open_files;                // Number of open files in this process
  int open_fds[MAX_PROC_FILES];      // Open file descriptors (0, 1, 2, ...)
  int file_indices[MAX_PROC_FILES];  // Matching indices in system file table (ftable.file)
};

// Top-level structure populated by the sysinfo() system call
struct sysinfo {
  uint64 freemem;                            // Amount of free physical memory (bytes)
  int num_files;                             // Total number of opening files in system
  struct file_info files[MAX_SYSTEM_FILES];  // List of opening files and their information
  int num_procs;                             // Total number of processes whose state is not UNUSED
  struct proc_info procs[MAX_PROCESSES];     // List of non-UNUSED processes and their information
};

#endif

