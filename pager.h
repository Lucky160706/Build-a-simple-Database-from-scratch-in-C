#ifndef PAGER_H
#define PAGER_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

#define PAGE_SIZE 4096
#define TABLE_MAX_PAGES 100
#define METADATA_PAGE_NUM 0
#define METADATA_PAGE_COUNT 1
#define NUM_ROWS_OFFSET 0
#define NUM_ROWS_SIZE sizeof(uint32_t)
#define INVALID_PAGE_NUM UINT32_MAX

typedef struct {
  int file_descriptor;  // Open database file descriptor

  off_t file_length;  // Total file size in bytes, including metadata

  uint32_t num_pages;  // Track the next available page number, including pages
                       // not yet saved to disk. Also the total number of
                       // logical pages, including unsaved pages.

  void* pages[TABLE_MAX_PAGES];  // Array of cached page pointers
} Pager;

// Allocate and initialize a new Pager.
Pager* new_pager(void);

// Release all pages, close the database file, and free the Pager.
void free_pager(Pager* pager);

// Open a database file and initializes its Pager
Pager* pager_open(const char* filename);

// Retrieve a cached page, load it from disk, or allocate a new page.
//
// Parameter:
// - pager: Manages the database file and cached pages.
// - page_num: Zero-based logical page number, excluding the metadata page.
void* get_page(Pager* pager, uint32_t page_num);

// Return the next unused logical page number.
// Return INVALID_PAGE_NUM if the Pager is invalid or full.
// This function does not allocate a page.
uint32_t get_unused_page_num(const Pager* pager);

// Flush a cached page to the database file.
// Return true on success, or false on failure.
bool flush_page(Pager* pager, uint32_t page_num);

// Flush all cached pages to the database file.
// Return true if all cached pages are written successfully
bool flush_all_pages(Pager* pager);

// Read the stored row count from the database metadata page
// Return True on success, or False on failure.
bool read_metadata(Pager* pager, uint32_t* num_rows);

// Write the row count to the database metadata page.
// Return True on success, or false on failure.
bool write_metadata(Pager* pager, uint32_t num_rows);

// Release the most recently allocated page if it has not been
// persisted to disk or linked into the tree.
// Return true on success or false if the page cannot be released.
bool pager_release_last_page(Pager* pager, uint32_t page_num);

#endif  // PAGER_H
