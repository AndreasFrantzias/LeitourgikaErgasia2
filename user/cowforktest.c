// Tests for the COW fork exercise.
//
// Most cases fork a process that holds 60% of physical memory. A fork
// that copies every page runs out of memory, so only a COW fork passes.

#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/memlayout.h"
#include "kernel/memstat.h"
#include "user/user.h"

#define BIG (((PHYSTOP - KERNBASE) / PGSIZE) * 6 / 10) // pages

// Allocate BIG pages and write a pattern to each one.
char *
bigalloc(void)
{
  char *p = sbrk(BIG * PGSIZE);

  expect(p != SBRK_ERROR, "sbrk() failed");
  for (int i = 0; i < BIG; i++)
    p[i * PGSIZE] = i & 0xff;
  return p;
}

// Check the pattern bigalloc() wrote.
int
bigintact(char *p)
{
  for (int i = 0; i < BIG; i++)
    if (p[i * PGSIZE] != (char)(i & 0xff))
      return 0;
  return 1;
}

void
cow_bigfork(void)
{
  bigalloc();
  for (int i = 0; i < 3; i++) {
    int pid = fork();
    expect(pid >= 0, "fork() of a large process failed");
    if (pid == 0)
      exit(0);
    expect(waitstatus() == 0, "child failed");
  }
}

// The parent writes first; the child checks it doesn't see those writes,
// then writes its own.
void
cow_write(void)
{
  char *p = bigalloc();
  int fds[2], pid;
  char c;

  expect(pipe(fds) == 0, "pipe() failed");
  pid = fork();
  expect(pid >= 0, "fork() of a large process failed");
  if (pid == 0) {
    expect(read(fds[0], &c, 1) == 1, "parent did not write");
    for (int i = 0; i < 100; i++)
      expect(p[i * PGSIZE] == (char)(i & 0xff),
             "parent's write reached the child");
    for (int i = 0; i < 100; i++)
      p[i * PGSIZE] = 'c';
    for (int i = 0; i < 100; i++)
      expect(p[i * PGSIZE] == 'c', "child lost its own write");
    exit(0);
  }
  for (int i = 0; i < 100; i++)
    p[i * PGSIZE] = 'p';
  for (int i = 0; i < 100; i++)
    expect(p[i * PGSIZE] == 'p', "parent lost its own write");
  expect(write(fds[1], "x", 1) == 1, "write() failed");
  expect(waitstatus() == 0, "child failed");
  for (int i = 0; i < 100; i++)
    expect(p[i * PGSIZE] == 'p', "child's write reached the parent");
  for (int i = 100; i < BIG; i++)
    expect(p[i * PGSIZE] == (char)(i & 0xff), "parent's pages changed");
}

void
cow_copyout(void)
{
  char *p = bigalloc();
  char buf[100];
  int fds[2], pid;

  memset(buf, 'x', sizeof(buf));
  expect(pipe(fds) == 0, "pipe() failed");
  expect(write(fds[1], buf, sizeof(buf)) == sizeof(buf), "write() failed");
  pid = fork();
  expect(pid >= 0, "fork() of a large process failed");
  if (pid == 0) {
    expect(read(fds[0], p, sizeof(buf)) == sizeof(buf), "read() failed");
    for (int i = 0; i < sizeof(buf); i++)
      expect(p[i] == 'x', "read() did not reach the child's page");
    exit(0);
  }
  expect(waitstatus() == 0, "child failed");
  expect(bigintact(p), "read() in the child changed the parent's page");
}

void
cow_oom(void)
{
  char *p = bigalloc();
  int pid = fork();

  expect(pid >= 0, "fork() of a large process failed");
  if (pid == 0) {
    for (int i = 0; i < BIG; i++)
      p[i * PGSIZE] = 0;
    exit(0); // not reached: there isn't memory for a copy of every page
  }
  expect(waitstatus() == -1, "child was not killed when out of memory");
  expect(bigintact(p), "parent's pages changed");
  pid = fork();
  expect(pid >= 0, "fork() failed after out of memory: pages leaked?");
  if (pid == 0)
    exit(0);
  expect(waitstatus() == 0, "child failed");
}

void
cow_copyout_oom(void)
{
  char *p = bigalloc();
  int fds[2], pid;

  expect(pipe(fds) == 0, "pipe() failed");
  expect(write(fds[1], "x", 1) == 1, "write() failed");
  pid = fork();
  expect(pid >= 0, "fork() of a large process failed");
  if (pid == 0) {
    int n = 0, extra[2];
    while (sbrk(PGSIZE) != SBRK_ERROR)
      n++;
    // A failed sbrk() can leave a page free; each pipe takes one.
    while (pipe(extra) == 0)
      ;
    expect(read(fds[0], p, 1) == -1, "read() into a COW page did not fail");
    expect(sbrk(-n * PGSIZE) != SBRK_ERROR, "sbrk() failed");
    expect(read(fds[0], p, 1) == 1 && p[0] == 'x',
           "read() into a COW page failed with free memory");
    exit(0);
  }
  expect(waitstatus() == 0, "child failed");
  expect(bigintact(p), "parent's pages changed");
}

void
cow_savings(void)
{
  struct memstat a, b;
  int pid;

  bigalloc();
  expect(memstat(&a) == 0, "memstat() failed");
  pid = fork();
  expect(pid >= 0, "fork() of a large process failed");
  if (pid == 0) {
    expect(memstat(&b) == 0, "memstat() failed");
    expect(a.freemem - b.freemem < 200, "fork() used too much memory");
    exit(0);
  }
  expect(waitstatus() == 0, "child failed");
}

// Sanity case: pages that sbrklazy() reserved but nobody touched.
void
cow_lazy(void)
{
  char *p = sbrklazy(10 * PGSIZE);
  int pid;

  expect(p != SBRK_ERROR, "sbrklazy() failed");
  pid = fork();
  expect(pid >= 0, "fork() failed");
  if (pid == 0) {
    for (int i = 0; i < 10; i++) {
      expect(p[i * PGSIZE] == 0, "lazy page is not zero");
      p[i * PGSIZE] = 1;
    }
    exit(0);
  }
  expect(waitstatus() == 0, "child failed");
}

// Sanity case: concurrent forks must not leak or lose pages.
void
cow_stress(void)
{
  struct memstat a, b;

  expect(memstat(&a) == 0, "memstat() failed");
  for (int c = 0; c < 4; c++) {
    if (fork() == 0) {
      char *p = sbrk(10 * PGSIZE);
      for (int i = 0; i < 20; i++) {
        int pid = fork();
        if (pid == 0) {
          for (int j = 0; j < 10; j++)
            p[j * PGSIZE] = j;
          exit(0);
        }
        if (pid < 0 || waitstatus() != 0)
          exit(1);
      }
      exit(0);
    }
  }
  for (int c = 0; c < 4; c++)
    expect(waitstatus() == 0, "child failed");
  expect(memstat(&b) == 0, "memstat() failed");
  expect(b.freemem == a.freemem, "free memory did not return");
}

int
main(void)
{
  runcase("cow_bigfork", cow_bigfork);
  runcase("cow_write", cow_write);
  runcase("cow_copyout", cow_copyout);
  runcase("cow_oom", cow_oom);
  runcase("cow_copyout_oom", cow_copyout_oom);
  runcase("cow_savings", cow_savings);
  runcase("cow_lazy", cow_lazy);
  runcase("cow_stress", cow_stress);
  testsdone();
}
