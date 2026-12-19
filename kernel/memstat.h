// Filled in by the memstat() system call.
struct memstat {
  uint64 freemem;  // free physical pages
  uint64 nproc;    // processes that are not UNUSED
  uint64 size;     // caller's memory size in pages, PGROUNDUP(p->sz) / PGSIZE
  uint64 resident; // user pages mapped in the caller's page table
};
