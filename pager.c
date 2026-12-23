#include "pager.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "file_utils.h"

Pager* new_pager(void) {
  Pager* pager = (Pager*)malloc(sizeof(Pager));

  if (pager == NULL) {
    return NULL;
  }

  pager->file_descriptor = -1;
  pager->file_length = 0;
  pager->num_pages = 0;

  for (uint32_t page_idx = 0; page_idx < TABLE_MAX_PAGES; page_idx++) {
    pager->pages[page_idx] = NULL;
  }

  return pager;
}

void free_pager(Pager* pager) {
  if (pager == NULL) {
    return;
  }

  for (uint32_t page_idx = 0; page_idx < TABLE_MAX_PAGES; page_idx++) {
    free(pager->pages[page_idx]);
  }

  close(pager->file_descriptor);

  free(pager);
}

Pager* pager_open(const char* filename) {
  int fd = open(filename, O_RDWR | O_CREAT, 0600);

  if (fd == -1) {
    perror("open");
    return NULL;
  }

  Pager* pager = new_pager();

  if (pager == NULL) {
    close(fd);
    return NULL;
  }

  pager->file_descriptor = fd;
  pager->file_length = get_file_length(fd);

  if (pager->file_length == -1) {
    perror("get_file_length");
    free_pager(pager);
    return NULL;
  } else if (pager->file_length == 0) {
    pager->num_pages = 0;
    return pager;
  } else if (pager->file_length % PAGE_SIZE != 0) {
    fprintf(stderr, "Error: Invalid database file size.\n");
    free_pager(pager);
    return NULL;
  }

  off_t num_data_pages = pager->file_length / PAGE_SIZE - METADATA_PAGE_COUNT;

  if (num_data_pages > TABLE_MAX_PAGES) {
    fprintf(stderr, "Error: Database exceeds maximum page capacity.\n");
    free_pager(pager);
    return NULL;
  }

  pager->num_pages = (uint32_t)num_data_pages;

  return pager;
}

void* get_page(Pager* pager, uint32_t page_num) {
  if (pager == NULL || page_num >= TABLE_MAX_PAGES) {
    return NULL;
  }

  // Convert the logical data page number to a physical page number
  // by accounting for the metadata pages at the start of the file.
  // Example: With one metadata page, logical page 0 maps to physical page 1.
  uint32_t physical_page_num = page_num + METADATA_PAGE_COUNT;

  int fd = pager->file_descriptor;

  void* page = pager->pages[page_num];

  // Return the page if it is already cached
  if (page != NULL) {
    return page;
  }

  // Validate the database file size.
  if (pager->file_length < 0 || pager->file_length % PAGE_SIZE != 0) {
    return NULL;
  }

  // Calculate the number of physical pages, including metadata.
  off_t num_disk_pages = pager->file_length / PAGE_SIZE;

  // Allocate memory for the requested page
  page = calloc(1, PAGE_SIZE);

  if (page == NULL) {
    return NULL;
  }

  // Load the page if it already exists on disk
  if (physical_page_num < num_disk_pages) {
    if (!read_page(fd, physical_page_num, page)) {
      free(page);
      return NULL;
    }
  }

  // Register the page in the cache
  pager->pages[page_num] = page;

  if (page_num >= pager->num_pages) {
    pager->num_pages = page_num + 1;
  }

  return page;
}

uint32_t get_unused_page_num(const Pager* pager) {
  if (pager == NULL || pager->num_pages >= TABLE_MAX_PAGES) {
    return INVALID_PAGE_NUM;
  }

  return pager->num_pages;
}

bool flush_page(Pager* pager, uint32_t page_num) {
  if (pager == NULL || page_num >= TABLE_MAX_PAGES) {
    return false;
  }

  // Convert the logical data page number to a physical page number
  // by accounting for the metadata pages at the start of the file.
  // Example: With one metadata page, logical page 0 maps to physical page 1.
  uint32_t physical_page_num = page_num + METADATA_PAGE_COUNT;

  int fd = pager->file_descriptor;

  void* page = pager->pages[page_num];

  if (page == NULL) {
    return false;
  }

  if (!write_page(fd, physical_page_num, page)) {
    return false;
  }

  // Extend the file length if the written page goes beyond
  // the current end of the file. Otherwise, keep it unchanged.
  off_t new_file_length = ((off_t)physical_page_num + 1) * PAGE_SIZE;

  if (new_file_length > pager->file_length) {
    pager->file_length = new_file_length;
  }

  return true;
}

bool flush_all_pages(Pager* pager) {
  for (uint32_t page_num = 0; page_num < TABLE_MAX_PAGES; page_num++) {
    if (pager->pages[page_num] != NULL) {
      if (!flush_page(pager, page_num)) {
        return false;
      }
    }
  }
  return true;
}

bool read_metadata(Pager* pager, uint32_t* num_rows) {
  if (pager == NULL || num_rows == NULL) {
    return false;
  }

  if (pager->file_length == 0) {
    *num_rows = 0;
    return true;
  }

  if (pager->file_length < 0 || pager->file_length % PAGE_SIZE != 0) {
    return false;
  }

  unsigned char metadata[PAGE_SIZE];

  if (read_page(pager->file_descriptor, 0, metadata)) {
    memcpy(num_rows, metadata, sizeof(uint32_t));
    return true;
  }

  return false;
}

bool write_metadata(Pager* pager, uint32_t num_rows) {
  if (pager == NULL) {
    return false;
  }

  unsigned char metadata[PAGE_SIZE] = {0};

  memcpy(metadata + NUM_ROWS_OFFSET, &num_rows, sizeof(uint32_t));

  if (!write_page(pager->file_descriptor, METADATA_PAGE_NUM, metadata)) {
    return false;
  }

  // Update file length if the metadata write extends the file
  if (pager->file_length < PAGE_SIZE) {
    pager->file_length = 0;
  }

  return true;
}

bool pager_release_last_page(Pager* pager, uint32_t page_num) {
  if (pager == NULL || pager->num_pages == 0) {
    return false;
  }

  uint32_t last_page_num = pager->num_pages - 1;

  if (page_num != last_page_num) {
    return false;
  }

  uint32_t physical_page_num = page_num + METADATA_PAGE_COUNT;

  uint32_t num_disk_pages = pager->file_length / PAGE_SIZE;

  if (physical_page_num < num_disk_pages) {
    return false;
  }

  if (pager->pages[page_num] == NULL) {
    return false;
  }

  free(pager->pages[page_num]);
  pager->pages[page_num] = NULL;

  --pager->num_pages;

  return true;
}
