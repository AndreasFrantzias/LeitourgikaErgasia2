
#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

//one shared memory segment
struct shmseg {
  int used;                  // slot in use
  int key;                   // key given to shmget()
  int npages;                // number of pages
  int nattach;               // processes that have it attached
  uint64 pa[SHMMAXPAGES];    // physical pages
};

struct {
  struct spinlock lock;
  struct shmseg seg[NSHM];
} shm;

void
shminit(void)
{
  initlock(&shm.lock, "shm");
}

//first virtual address of a process's shared memory at slot i
static uint64
slotva(int i)
{
  return SHMBASE + (uint64)i * SHMMAXPAGES * PGSIZE;
}

// Map segment id into pagetable at slot i
static int
shmmap(pagetable_t pagetable, int i, int id)
{
  struct shmseg *s = &shm.seg[id];

  for (int j = 0; j < s->npages; j++) {
    if (mappages(pagetable, slotva(i) + j * PGSIZE, PGSIZE, s->pa[j],
                 PTE_R | PTE_W | PTE_U) != 0) {
      uvmunmap(pagetable, slotva(i), j, 1); // drops the references taken
      return -1;
    }
    krefinc(s->pa[j]);
  }
  s->nattach++;
  return 0;
}

//unmap slot i of proccess p from pagetable and drop attachment
static void
shmunmap(struct proc *p, pagetable_t pagetable, int i)
{
  int id = p->shm[i] - 1;
  struct shmseg *s = &shm.seg[id];

  acquire(&shm.lock);
  uvmunmap(pagetable, slotva(i), s->npages, 1);
  p->shm[i] = 0;
  if (--s->nattach == 0) {
    for (int j = 0; j < s->npages; j++)
      kfree((void *)s->pa[j]); // the segment's own reference
    s->used = 0;
  }
  release(&shm.lock);
}

//creates new shared memory segment
int
shmget(int key, int npages)
{
  struct shmseg *s, *free = 0;
  int j;

  if (npages < 1 || npages > SHMMAXPAGES)
    return -1;

  acquire(&shm.lock);
  for (s = shm.seg; s < &shm.seg[NSHM]; s++) {
    if (s->used && s->key == key) {
      int id = (s->npages == npages) ? s - shm.seg : -1;
      release(&shm.lock);
      return id;
    }
    if (!s->used && free == 0)
      free = s;
  }
  if (free == 0) {
    release(&shm.lock);
    return -1;
  }

  for (j = 0; j < npages; j++) {
    void *mem = kalloc();
    if (mem == 0) {
      while (--j >= 0)
        kfree((void *)free->pa[j]);
      release(&shm.lock);
      return -1;
    }
    memset(mem, 0, PGSIZE);
    free->pa[j] = (uint64)mem;
  }
  free->used = 1;
  free->key = key;
  free->npages = npages;
  free->nattach = 0;
  release(&shm.lock);
  return free - shm.seg;
}

//attach segment id to process's pagetable
uint64
shmat(int id)
{
  struct proc *p = myproc();
  int i, slot = -1;

  if (id < 0 || id >= NSHM)
    return -1;
  for (i = 0; i < NSHMPROC; i++) {
    if (p->shm[i] == id + 1)
      return -1; // already attached
    if (p->shm[i] == 0 && slot < 0)
      slot = i;
  }
  if (slot < 0)
    return -1; // NSHMPROC already attached

  acquire(&shm.lock);
  if (!shm.seg[id].used || shmmap(p->pagetable, slot, id) < 0) {
    release(&shm.lock);
    return -1;
  }
  release(&shm.lock);
  p->shm[slot] = id + 1;
  return slotva(slot);
}

//detach segment at slot i from process's pagetable
int
shmdt(uint64 addr)
{
  struct proc *p = myproc();

  for (int i = 0; i < NSHMPROC; i++) {
    if (p->shm[i] && addr == slotva(i)) {
      shmunmap(p, p->pagetable, i);
      return 0;
    }
  }
  return -1;
}

//detach every segment of p,
void
shmdetachall(struct proc *p, pagetable_t pagetable)
{
  for (int i = 0; i < NSHMPROC; i++)
    if (p->shm[i])
      //unmapp from pagetable
      shmunmap(p, pagetable, i);
}

// Give child np the same attachments as p, at the same slots.
int
shmfork(struct proc *p, struct proc *np)
{
  for (int i = 0; i < NSHMPROC; i++) {
    if (p->shm[i] == 0)
      continue;
    acquire(&shm.lock);
    if (shmmap(np->pagetable, i, p->shm[i] - 1) < 0) {
      release(&shm.lock);
      return -1;
    }
    release(&shm.lock);
    np->shm[i] = p->shm[i];
  }
  return 0;
}
