#include "db.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

Table* db_open(const char* filename) {
  Pager* pager = pager_open(filename);

  if (pager == NULL) {
    fprintf(stderr, "Cannot allocate pager.\n");
    return NULL;
  }

  // Calculate the number of physical pages, including the metadata
  off_t num_disk_pages = pager->file_length / PAGE_SIZE;

  // Exclude metadata pages from the data page count
  off_t num_data_pages = 0;

  if (num_disk_pages >= METADATA_PAGE_COUNT) {
    num_data_pages = num_disk_pages - METADATA_PAGE_COUNT;
  }

  // Reject databases exceeding the page capacity.
  if (num_data_pages > TABLE_MAX_PAGES) {
    free_pager(pager);
    return NULL;
  }

  // Read the stored row count from the metadata page.
  uint32_t num_rows = 0;

  if (!read_metadata(pager, &num_rows)) {
    free_pager(pager);
    return NULL;
  }

  // Reject databases exceeding the row capacity.
  if (num_rows > TABLE_MAX_ROWS) {
    free_pager(pager);
    return NULL;
  }

  // Calculate the minimum number of data pages required.
  uint32_t required_pages = (num_rows + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;

  // Reject databases without enough pages to store their rows.
  if (required_pages > num_data_pages) {
    printf("%d %lld\n", required_pages, num_data_pages);
    free_pager(pager);
    return NULL;
  }

  // Allocate and initialize the Table.
  Table* table = new_table(pager);

  if (table == NULL) {
    fprintf(stderr, "Cannot allocate table.\n");
    free_pager(pager);
    return NULL;
  }

  // Restore the row count from metadata
  table->num_rows = num_rows;

  return table;
}

bool db_close(Table* table) {
  if (table == NULL) {
    return false;
  }

  Pager* pager = table->pager;

  bool success = false;

  if (pager != NULL && flush_all_pages(pager)) {
    if (write_metadata(pager, table->num_rows)) {
      if (fsync(pager->file_descriptor) == 0) {
        success = true;
      }
    }
  }

  free_table(table);

  return success;
}