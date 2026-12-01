#include "types.h"
#include "riscv.h"
#include "param.h"
#include "defs.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "sysinfo.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return wait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int n;

  argint(0, &n);
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;


  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}


#ifdef LAB_PGTBL
int
sys_pgpte(void)
{
  uint64 va;
  struct proc *p;  

  p = myproc();
  argaddr(0, &va);
  pte_t *pte = pgpte(p->pagetable, va);
  if(pte != 0) {
      return (uint64) *pte;
  }
  return 0;
}
#endif

#ifdef LAB_PGTBL
int
sys_kpgtbl(void)
{
  struct proc *p;  

  p = myproc();
  vmprint(p->pagetable);
  return 0;
}
#endif


uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_trace(void)
{
  int mask;
  argint(0, &mask);
  myproc()->trace_mask = mask;
  return 0;
}

uint64
sys_sysinfo(void)
{
  uint64 uaddr;
  argaddr(0, &uaddr);

  static struct sysinfo kinfo;
  static void *file_ptrs[MAX_SYSTEM_FILES];
  static struct spinlock sysinfo_lock;
  static int lock_initialized = 0;

  if(!lock_initialized) {
    initlock(&sysinfo_lock, "sysinfo");
    lock_initialized = 1;
  }

  acquire(&sysinfo_lock);
  memset(&kinfo, 0, sizeof(kinfo));
  memset(file_ptrs, 0, sizeof(file_ptrs));

  kinfo.freemem = freemem();
  kinfo.num_files = collect_file_info(kinfo.files, file_ptrs, MAX_SYSTEM_FILES);
  kinfo.num_procs = collect_proc_info(&kinfo, file_ptrs, kinfo.num_files);

  struct proc *p = myproc();
  if(copyout(p->pagetable, uaddr, (char *)&kinfo, sizeof(kinfo)) < 0) {
    release(&sysinfo_lock);
    return -1;
  }

  release(&sysinfo_lock);
  return 0;
}

uint64
sys_pgaccess(void)
{
  uint64 base;
  int len;
  uint64 mask_addr;

  argaddr(0, &base);
  argint(1, &len);
  argaddr(2, &mask_addr);

  if(len < 0 || len > 64)
    return -1;

  struct proc *p = myproc();
  uint64 mask = 0;

  for(int i = 0; i < len; i++) {
    uint64 va = PGROUNDDOWN(base) + (uint64)i * PGSIZE;
    if(va >= MAXVA)
      return -1;
    pte_t *pte = walk(p->pagetable, va, 0);
    if(pte != 0 && (*pte & PTE_V) && (*pte & PTE_U) && (*pte & PTE_A)) {
      mask |= (1UL << i);
      *pte &= ~PTE_A;
    }
  }

  sfence_vma();

  int copy_bytes = (len <= 32) ? sizeof(uint32) : sizeof(uint64);
  if(copyout(p->pagetable, mask_addr, (char *)&mask, copy_bytes) < 0)
    return -1;

  return 0;
}
