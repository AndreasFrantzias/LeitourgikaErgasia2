// Tests for the shared memory exercise: shmget(), shmat() and shmdt().
//
// Each case uses its own keys. shm_errors runs last because it leaves
// segments that were never attached, and those stay until reboot.

#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/riscv.h"
#include "kernel/memlayout.h"
#include "kernel/memstat.h"
#include "user/user.h"

#define SHMERR ((char *)-1)

void
shm_share(void)
{
  int id = shmget(7, 4);
  char *p;

  expect(id >= 0, "shmget() failed");
  p = shmat(id);
  expect(p == (char *)SHMBASE, "first shmat() is not at SHMBASE");
  if (fork() == 0) {
    for (int i = 0; i < 4; i++)
      p[i * PGSIZE] = 'a' + i;
    exit(0);
  }
  expect(waitstatus() == 0, "child failed");
  for (int i = 0; i < 4; i++)
    expect(p[i * PGSIZE] == 'a' + i, "parent does not see the child's write");
  expect(shmdt(p) == 0, "shmdt() failed");
}

// The child attaches on its own, after the parent, instead of inheriting.
void
shm_attach(void)
{
  int fds[2], id;
  char *p, c;

  expect(pipe(fds) == 0, "pipe() failed");
  if (fork() == 0) {
    close(fds[1]);
    expect(read(fds[0], &c, 1) == 1, "parent did not attach");
    id = shmget(8, 2);
    p = shmat(id);
    expect(id >= 0 && p != SHMERR, "child could not attach");
    p[0] = 'z';
    p[PGSIZE] = 'y';
    exit(0);
  }
  id = shmget(8, 2);
  expect(id >= 0, "shmget() failed");
  p = shmat(id);
  expect(p != SHMERR, "shmat() failed");
  expect(write(fds[1], "x", 1) == 1, "write() failed");
  expect(waitstatus() == 0, "child failed");
  expect(p[0] == 'z' && p[PGSIZE] == 'y',
         "parent does not see the child's write");
}

void
shm_detach(void)
{
  int id = shmget(9, 1);
  char *p;

  expect(id >= 0, "shmget() failed");
  p = shmat(id);
  expect(p != SHMERR, "shmat() failed");
  expect(shmdt(p) == 0, "shmdt() failed");
  expect(pipe((int *)p) == -1, "detached page is still mapped");
  if (fork() == 0) {
    p[0] = 1;
    exit(0); // not reached: the page is gone
  }
  expect(waitstatus() == -1, "touching a detached page did not kill");
  expect(shmdt(p) == -1, "second shmdt() did not fail");
  expect(shmdt((void *)0x1000) == -1, "shmdt() of a bad address did not fail");
}

void
shm_sbrk(void)
{
  while ((uint64)sbrk(0) + (1 << 30) <= SHMBASE)
    expect(sbrklazy(1 << 30) != SBRK_ERROR, "sbrklazy() failed");
  expect(sbrklazy(SHMBASE - (uint64)sbrk(0)) != SBRK_ERROR,
         "sbrklazy() up to SHMBASE failed");
  expect(sbrklazy(PGSIZE) == SBRK_ERROR, "heap grew above SHMBASE");
  expect(sbrk(PGSIZE) == SBRK_ERROR, "heap grew above SHMBASE");
}

void
shm_free(void)
{
  struct memstat a, b, c, d;
  char *argv[] = {"echo", "exec-ok", 0};
  char *p;
  int id;

  expect(memstat(&a) == 0, "memstat() failed");
  id = shmget(20, 4);
  expect(id >= 0, "shmget() failed");
  expect(memstat(&b) == 0, "memstat() failed");
  expect(a.freemem - b.freemem >= 4 && a.freemem - b.freemem <= 5,
         "shmget() did not allocate 4 pages");
  p = shmat(id);
  expect(p != SHMERR, "shmat() failed");
  expect(memstat(&c) == 0, "memstat() failed");
  expect(b.freemem - c.freemem <= 1, "shmat() allocated memory");
  if (fork() == 0) {
    exec("echo", argv);
    exit(1);
  }
  expect(waitstatus() == 0, "child failed");
  expect(shmdt(p) == 0, "shmdt() failed");
  expect(memstat(&d) == 0, "memstat() failed");
  expect(d.freemem + 2 >= a.freemem && d.freemem <= a.freemem + 2,
         "segment was not freed");
}

void
shm_resident(void)
{
  struct memstat a, b;
  int id = shmget(21, 4);

  expect(id >= 0, "shmget() failed");
  expect(memstat(&a) == 0, "memstat() failed");
  expect(shmat(id) != SHMERR, "shmat() failed");
  expect(memstat(&b) == 0, "memstat() failed");
  expect(b.resident == a.resident + 4, "resident does not count shared pages");
}

void
shm_errors(void)
{
  int id, n;

  id = shmget(10, 2);
  expect(id >= 0, "shmget() failed");
  expect(shmat(id) != SHMERR, "shmat() failed");
  expect(shmget(10, 3) == -1, "shmget() of an existing key with a new size");
  expect(shmget(11, SHMMAXPAGES + 1) == -1, "shmget() of too many pages");
  expect(shmget(11, 0) == -1, "shmget() of 0 pages");
  expect(shmat(id) == SHMERR, "same segment attached twice");
  expect(shmat(-1) == SHMERR && shmat(NSHM) == SHMERR,
         "shmat() of a bad id did not fail");
  for (int i = 1; i < NSHMPROC; i++) {
    id = shmget(11 + i, 1);
    expect(id >= 0, "shmget() failed");
    expect(shmat(id) != SHMERR, "shmat() failed");
  }
  id = shmget(20 + NSHMPROC, 1);
  expect(id >= 0, "shmget() failed");
  expect(shmat(id) == SHMERR, "more than NSHMPROC attachments");
  // At least NSHMPROC + 1 segments exist now, so shmget() must fail
  // before n reaches NSHM - NSHMPROC.
  for (n = 0; n <= NSHM && shmget(100 + n, 1) >= 0; n++)
    ;
  expect(n < NSHM - NSHMPROC, "more than NSHM segments");
}

int
main(void)
{
  runcase("shm_share", shm_share);
  runcase("shm_attach", shm_attach);
  runcase("shm_detach", shm_detach);
  runcase("shm_sbrk", shm_sbrk);
  runcase("shm_free", shm_free);
  runcase("shm_resident", shm_resident);
  runcase("shm_errors", shm_errors);
  testsdone();
}
