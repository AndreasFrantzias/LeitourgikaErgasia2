// Tests for the system calls exercise: systrace() and memstat().

#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/syscall.h"
#include "kernel/memstat.h"
#include "user/user.h"

void
systrace_basic(void)
{
  expect(systrace(1 << SYS_getpid) == 0, "systrace() failed");
  getpid();
  uptime(); // not in the mask: must not be traced
  systrace(0);
}

void
systrace_error(void)
{
  expect(systrace(1 << SYS_close) == 0, "systrace() failed");
  close(-1);
  systrace(0);
}

// The child inherits the mask. It prints its pid right after its traced
// getpid(), so grade.py can match the two lines together.
void
systrace_fork(void)
{
  int pid;

  expect(systrace(1 << SYS_getpid) == 0, "systrace() failed");
  pid = fork();
  expect(pid >= 0, "fork() failed");
  if (pid == 0) {
    pid = getpid();
    printf("child %d\n", pid);
    exit(0);
  }
  expect(waitstatus() == 0, "child failed");
}

void
memstat_size(void)
{
  struct memstat a, b;

  expect(memstat(&a) == 0, "memstat() failed");
  expect(sbrk(3 * PGSIZE) != SBRK_ERROR, "sbrk() failed");
  expect(memstat(&b) == 0, "memstat() failed");
  expect(b.size == a.size + 3, "size did not grow by 3 pages");
}

void
memstat_freemem(void)
{
  struct memstat a, b;

  expect(memstat(&a) == 0, "memstat() failed");
  expect(sbrk(10 * PGSIZE) != SBRK_ERROR, "sbrk() failed");
  expect(memstat(&b) == 0, "memstat() failed");
  // 10 data pages, plus at most two page-table pages.
  expect(a.freemem - b.freemem >= 10 && a.freemem - b.freemem <= 12,
         "freemem did not drop by 10 pages");
}

void
memstat_nproc(void)
{
  struct memstat a, b;
  int pid;

  expect(memstat(&a) == 0, "memstat() failed");
  pid = fork();
  expect(pid >= 0, "fork() failed");
  if (pid == 0)
    exit(0); // a zombie still counts until it is waited for
  expect(memstat(&b) == 0, "memstat() failed");
  expect(waitstatus() == 0, "child failed");
  expect(b.nproc == a.nproc + 1, "nproc did not grow by 1");
}

void
memstat_badptr(void)
{
  struct memstat st;

  expect(memstat(&st) == 0, "memstat() failed");
  expect(memstat((struct memstat *)0xffffffffffffUL) == -1,
         "memstat() accepted a bad pointer");
}

int
main(void)
{
  runcase("systrace_basic", systrace_basic);
  runcase("systrace_error", systrace_error);
  runcase("systrace_fork", systrace_fork);
  runcase("memstat_size", memstat_size);
  runcase("memstat_freemem", memstat_freemem);
  runcase("memstat_nproc", memstat_nproc);
  runcase("memstat_badptr", memstat_badptr);
  testsdone();
}
