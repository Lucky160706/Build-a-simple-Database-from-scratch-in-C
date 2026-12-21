#include "meta_command.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

#include "statement.h"

// Display the database's internal storage constants.
static void print_constants(void) {
  printf("\nStorage constants:\n");

  printf("  %-22s : %zu\n", "COLUMN_USERNAME_SIZE",
         (size_t)COLUMN_USERNAME_SIZE);
  printf("  %-22s : %zu\n", "COLUMN_EMAIL_SIZE", (size_t)COLUMN_EMAIL_SIZE);
  printf("  %-22s : %zu\n", "ID_SIZE", (size_t)ID_SIZE);
  printf("  %-22s : %zu\n", "USERNAME_SIZE", (size_t)USERNAME_SIZE);
  printf("  %-22s : %zu\n", "EMAIL_SIZE", (size_t)EMAIL_SIZE);
  printf("  %-22s : %zu\n", "ROW_SIZE", (size_t)ROW_SIZE);
  printf("  %-22s : %zu\n", "PAGE_SIZE", (size_t)PAGE_SIZE);
  printf("  %-22s : %zu\n", "ROWS_PER_PAGE", (size_t)ROWS_PER_PAGE);
  printf("  %-22s : %zu\n", "TABLE_MAX_PAGES", (size_t)TABLE_MAX_PAGES);
  printf("  %-22s : %zu\n", "TABLE_MAX_ROWS", (size_t)TABLE_MAX_ROWS);
  printf("  %-22s : %zu\n", "METADATA_PAGE_COUNT", (size_t)METADATA_PAGE_COUNT);
  printf("  %-22s : %zu\n", "MAX_BATCH_SIZE", (size_t)MAX_BATCH_SIZE);

  printf("\n");
}

// Display runtime database and storage statistics.
static void print_stats(const Table* table) {
  const Pager* pager = table->pager;

  uint32_t num_rows = table->num_rows;
  uint32_t available_rows = TABLE_MAX_ROWS - num_rows;

  // Calculate the number of pages required to store all rows.
  uint32_t required_pages = (num_rows + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;

  // Count pages currently loaded into the cache.
  uint32_t cached_pages = 0;

  for (uint32_t i = 0; i < TABLE_MAX_PAGES; i++) {
    if (pager->pages[i] != NULL) {
      cached_pages++;
    }
  }

  // Count existing data pages, excluding metadata.
  off_t disk_data_pages = 0;

  if (pager->file_length >= PAGE_SIZE) {
    disk_data_pages = pager->file_length / PAGE_SIZE - METADATA_PAGE_COUNT;
  }

  // Calculate memory usage and table utilization.
  size_t cache_memory = (size_t)cached_pages * PAGE_SIZE;

  double utilization = (double)num_rows / TABLE_MAX_ROWS * 100.0;

  size_t metadata_size = pager->file_length >= PAGE_SIZE ? PAGE_SIZE : 0;

  printf("\nDatabase statistics:\n");
  printf("  %-22s : %" PRIu32 "\n", "Total rows", num_rows);
  printf("  %-22s : %zu\n", "Maximum rows", (size_t)TABLE_MAX_ROWS);
  printf("  %-22s : %" PRIu32 "\n", "Available rows", available_rows);
  printf("  %-22s : %.2f%%\n", "Table utilization", utilization);

  printf("\nPage statistics:\n");
  printf("  %-22s : %" PRIu32 "\n", "Required data pages", required_pages);
  printf("  %-22s : %" PRIu32 "\n", "Cached data pages", cached_pages);
  printf("  %-22s : %jd\n", "Disk data pages", (intmax_t)disk_data_pages);
  printf("  %-22s : %zu\n", "Maximum data pages", (size_t)TABLE_MAX_PAGES);
  printf("  %-22s : %zu bytes\n", "Cache memory", cache_memory);

  printf("\nFile statistics:\n");
  printf("  %-22s : %jd bytes\n", "File size", (intmax_t)pager->file_length);
  printf("  %-22s : %zu bytes\n", "Metadata size", metadata_size);

  printf("\n");
}

// Display the storage and cache status of individual pages.
static void print_pages(const Table* table) {
  const Pager* pager = table->pager;

  printf("\nMetadata:\n");
  printf("  Physical page: %d\n", METADATA_PAGE_NUM);
  printf("  Size: %zu bytes\n", (size_t)PAGE_SIZE);
  printf("  On disk: %s\n", pager->file_length >= PAGE_SIZE ? "Yes" : "No");

  printf("\nData pages:\n");
  printf("  %-10s %-10s %-12s %-8s %-8s %-8s\n", "Logical", "Physical",
         "Offset", "Rows", "Cached", "On disk");

  for (uint32_t page_num = 0; page_num < TABLE_MAX_PAGES; page_num++) {
    // Map the logical page to its physical location.
    uint32_t physical_page_num = page_num + METADATA_PAGE_COUNT;

    off_t offset = (off_t)physical_page_num * PAGE_SIZE;

    // Check whether the page is cached or stored on disk.
    bool is_cached = pager->pages[page_num] != NULL;

    bool is_on_disk = offset + PAGE_SIZE <= pager->file_length;

    // Calculate the number of valid rows in this page.
    uint32_t first_row = page_num * ROWS_PER_PAGE;
    uint32_t rows_in_page = 0;

    if (first_row < table->num_rows) {
      rows_in_page = table->num_rows - first_row;

      if (rows_in_page > ROWS_PER_PAGE) {
        rows_in_page = ROWS_PER_PAGE;
      }
    }

    // Skip completely unused pages.
    if (!is_cached && !is_on_disk && rows_in_page == 0) {
      continue;
    }

    printf("  %-10" PRIu32 " %-10" PRIu32 " %-12jd %-8" PRIu32 " %-8s %-8s\n",
           page_num, physical_page_num, (intmax_t)offset, rows_in_page,
           is_cached ? "Yes" : "No", is_on_disk ? "Yes" : "No");
  }

  printf("\n");
}

// Display all supported meta commands and SQL commands.
static void print_help(void) {
  printf("\nAvailable commands:\n");

  printf("\nMeta commands:\n");
  printf("  %-45s %s\n", ".help", "Show available commands");
  printf("  %-45s %s\n", ".exit", "Save and close the database");
  printf("  %-45s %s\n", ".constants", "Display storage constants");
  printf("  %-45s %s\n", ".stats", "Display database statistics");
  printf("  %-45s %s\n", ".pages", "Display individual page information");

  printf("\nSQL commands:\n");
  printf("  %-45s %s\n", "insert <id> <username> <email>", "Insert a new row");
  printf("  %-45s %s\n", "select", "Display all rows");
  printf("  %-45s %s\n", "delete <id>", "Delete a row");
  printf("  %-45s %s\n", "update <id> <username> <email>",
         "Update an existing row");
  printf("  %-45s %s\n", "batch_set <id> <username> <email> ...",
         "Update multiple existing rows atomically");

  printf("\n");
}

// Return value:    META_COMMAND_EXIT, META_COMMAND_UNRECOGNIZED_COMMAND,
MetaCommandResult do_meta_command(InputBuffer* input_buffer,
                                  const Table* table) {
  if (strcmp(input_buffer->buffer, ".exit") == 0) {
    return META_COMMAND_EXIT;
  } else if (strcmp(input_buffer->buffer, ".help") == 0) {
    print_help();
    return META_COMMAND_SUCCESS;
  } else if (strcmp(input_buffer->buffer, ".constants") == 0) {
    print_constants();
    return META_COMMAND_SUCCESS;
  } else if (strcmp(input_buffer->buffer, ".stats") == 0) {
    print_stats(table);
    return META_COMMAND_SUCCESS;
  } else if (strcmp(input_buffer->buffer, ".pages") == 0) {
    print_pages(table);
    return META_COMMAND_SUCCESS;
  } else {
    return META_COMMAND_UNRECOGNIZED_COMMAND;
  }
}
