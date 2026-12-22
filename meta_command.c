#include "meta_command.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

#include "btree.h"
#include "cursor.h"
#include "statement.h"

// Print database storage and B+ tree layout constants.
static void print_constants(void);

// Print database storage, B+ tree, and page cache statistics.
static void print_stats(const Table* table);

// Print allocated page information and cached B+ tree node details.
static void print_pages(const Table* table);

// Display all supported meta commands and SQL commands.
static void print_help(void);

// Print the structure and keys of the current B+ tree.
static void print_tree(const Table* table);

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
  } else if (strcmp(input_buffer->buffer, ".tree") == 0) {
    print_tree(table);
    return META_COMMAND_SUCCESS;
  } else {
    return META_COMMAND_UNRECOGNIZED_COMMAND;
  }
}

static void print_constants(void) {
  printf("\nStorage constants:\n");

  printf("  %-28s : %zu\n", "PAGE_SIZE", (size_t)PAGE_SIZE);
  printf("  %-28s : %zu\n", "TABLE_MAX_PAGES", (size_t)TABLE_MAX_PAGES);
  printf("  %-28s : %zu\n", "METADATA_PAGE_COUNT", (size_t)METADATA_PAGE_COUNT);

  printf("\nRow constants:\n");

  printf("  %-28s : %zu\n", "COLUMN_USERNAME_SIZE",
         (size_t)COLUMN_USERNAME_SIZE);
  printf("  %-28s : %zu\n", "COLUMN_EMAIL_SIZE", (size_t)COLUMN_EMAIL_SIZE);
  printf("  %-28s : %zu\n", "ID_SIZE", (size_t)ID_SIZE);
  printf("  %-28s : %zu\n", "USERNAME_SIZE", (size_t)USERNAME_SIZE);
  printf("  %-28s : %zu\n", "EMAIL_SIZE", (size_t)EMAIL_SIZE);
  printf("  %-28s : %zu\n", "ROW_SIZE", (size_t)ROW_SIZE);

  printf("\nCommon node constants:\n");

  printf("  %-28s : %zu\n", "NODE_TYPE_SIZE", (size_t)NODE_TYPE_SIZE);
  printf("  %-28s : %zu\n", "IS_ROOT_SIZE", (size_t)IS_ROOT_SIZE);
  printf("  %-28s : %zu\n", "PARENT_POINTER_SIZE", (size_t)PARENT_POINTER_SIZE);
  printf("  %-28s : %zu\n", "COMMON_NODE_HEADER_SIZE",
         (size_t)COMMON_NODE_HEADER_SIZE);

  printf("\nLeaf node constants:\n");

  printf("  %-28s : %zu\n", "LEAF_NODE_NUM_CELLS_SIZE",
         (size_t)LEAF_NODE_NUM_CELLS_SIZE);
  printf("  %-28s : %zu\n", "LEAF_NODE_HEADER_SIZE",
         (size_t)LEAF_NODE_HEADER_SIZE);
  printf("  %-28s : %zu\n", "LEAF_NODE_KEY_SIZE", (size_t)LEAF_NODE_KEY_SIZE);
  printf("  %-28s : %zu\n", "LEAF_NODE_VALUE_SIZE",
         (size_t)LEAF_NODE_VALUE_SIZE);
  printf("  %-28s : %zu\n", "LEAF_NODE_CELL_SIZE", (size_t)LEAF_NODE_CELL_SIZE);
  printf("  %-28s : %zu\n", "LEAF_NODE_SPACE_FOR_CELLS",
         (size_t)LEAF_NODE_SPACE_FOR_CELLS);
  printf("  %-28s : %zu\n", "LEAF_NODE_MAX_CELLS", (size_t)LEAF_NODE_MAX_CELLS);

  size_t unused_space =
      LEAF_NODE_SPACE_FOR_CELLS - LEAF_NODE_MAX_CELLS * LEAF_NODE_CELL_SIZE;

  printf("  %-28s : %zu\n", "LEAF_NODE_UNUSED_SPACE", unused_space);

  printf("\nExecution constants:\n");

  printf("  %-28s : %zu\n", "MAX_BATCH_SIZE", (size_t)MAX_BATCH_SIZE);

  printf("\n");
}

static void print_stats(const Table* table) {
  if (table == NULL || table->pager == NULL) {
    printf("Error: Invalid table.\n");
    return;
  }

  const Pager* pager = table->pager;

  uint32_t cached_pages = 0;

  // Count pages currently loaded into memory.
  for (uint32_t i = 0; i < TABLE_MAX_PAGES; i++) {
    if (pager->pages[i] != NULL) {
      cached_pages++;
    }
  }

  // Count existing data pages, excluding metadata.
  uint32_t disk_pages = 0;

  if (pager->file_length >= PAGE_SIZE) {
    disk_pages =
        (uint32_t)(pager->file_length / PAGE_SIZE) - METADATA_PAGE_COUNT;
  }

  size_t cache_memory = (size_t)cached_pages * PAGE_SIZE;

  // Calculate capacity usage for the current single-leaf tree.
  size_t available_cells = LEAF_NODE_MAX_CELLS - table->num_rows;

  double utilization = (double)table->num_rows / LEAF_NODE_MAX_CELLS * 100.0;

  printf("\nDatabase statistics:\n");

  printf("  %-25s : %zu\n", "Total rows", (size_t)table->num_rows);
  printf("  %-25s : %zu\n", "Root page number", (size_t)table->root_page_num);

  printf("\nB+ tree statistics:\n");

  printf("  %-25s : %zu\n", "Tree height", (size_t)1);
  printf("  %-25s : %zu\n", "Leaf capacity", (size_t)LEAF_NODE_MAX_CELLS);
  printf("  %-25s : %zu\n", "Available cells", available_cells);
  printf("  %-25s : %.2f%%\n", "Leaf utilization", utilization);

  printf("\nPage statistics:\n");

  printf("  %-25s : %zu\n", "Allocated data pages", (size_t)pager->num_pages);
  printf("  %-25s : %zu\n", "Maximum data pages", (size_t)TABLE_MAX_PAGES);
  printf("  %-25s : %zu\n", "Data pages on disk", (size_t)disk_pages);
  printf("  %-25s : %zu\n", "Cached pages", (size_t)cached_pages);

  printf("\nMemory and disk statistics:\n");

  printf("  %-25s : %zu bytes\n", "Page cache memory", cache_memory);
  printf("  %-25s : %jd bytes\n", "Database file size",
         (intmax_t)pager->file_length);

  printf("\n");
}
static void print_pages(const Table* table) {
  if (table == NULL || table->pager == NULL) {
    printf("Error: Invalid table.\n");
    return;
  }

  const Pager* pager = table->pager;

  printf("\nDatabase pages:\n");

  // Display the reserved metadata page.
  printf("\nMetadata page:\n");
  printf("  %-22s : %u\n", "Physical page", (unsigned int)METADATA_PAGE_NUM);
  printf("  %-22s : 0 bytes\n", "File offset");
  printf("  %-22s : %s\n", "On disk",
         pager->file_length >= PAGE_SIZE ? "Yes" : "No");

  // Display all allocated data pages.
  for (uint32_t page_num = 0; page_num < pager->num_pages; page_num++) {
    uint32_t physical_page_num = page_num + METADATA_PAGE_COUNT;

    off_t file_offset = (off_t)physical_page_num * PAGE_SIZE;

    bool on_disk = pager->file_length >= file_offset + PAGE_SIZE;

    const void* node = pager->pages[page_num];

    printf("\nData page %" PRIu32 ":\n", page_num);

    printf("  %-22s : %" PRIu32 "\n", "Physical page", physical_page_num);
    printf("  %-22s : %jd bytes\n", "File offset", (intmax_t)file_offset);
    printf("  %-22s : %s\n", "Cached", node != NULL ? "Yes" : "No");
    printf("  %-22s : %s\n", "On disk", on_disk ? "Yes" : "No");

    // Skip node details if the page is not cached.
    if (node == NULL) {
      continue;
    }

    NodeType type = get_node_type(node);

    printf("  %-22s : %s\n", "Root node", is_node_root(node) ? "Yes" : "No");

    uint32_t parent = get_node_parent(node);

    if (parent == INVALID_PAGE_NUM) {
      printf("  %-22s : None\n", "Parent page");
    } else {
      printf("  %-22s : %" PRIu32 "\n", "Parent page", parent);
    }

    switch (type) {
      case NODE_LEAF: {
        uint32_t num_cells = leaf_node_num_cells(node);

        printf("  %-22s : Leaf\n", "Node type");
        printf("  %-22s : %" PRIu32 "\n", "Occupied cells", num_cells);
        printf("  %-22s : %zu\n", "Maximum cells", (size_t)LEAF_NODE_MAX_CELLS);

        if (num_cells > LEAF_NODE_MAX_CELLS) {
          printf("  Error: Invalid cell count.\n");
          break;
        }

        printf("  %-22s : %zu\n", "Available cells",
               LEAF_NODE_MAX_CELLS - num_cells);

        if (num_cells > 0) {
          printf("  %-22s : %" PRIu32 "\n", "Minimum key",
                 leaf_node_key(node, 0));

          printf("  %-22s : %" PRIu32 "\n", "Maximum key",
                 leaf_node_key(node, num_cells - 1));
        }

        break;
      }

      case NODE_INTERNAL:
        printf("  %-22s : Internal\n", "Node type");
        break;

      default:
        printf("  %-22s : Invalid\n", "Node type");
        break;
    }
  }

  printf("\n");
}

static void print_help(void) {
  printf("\nAvailable commands:\n");

  printf("\nMeta commands:\n");
  printf("  %-45s %s\n", ".help", "Show available commands");
  printf("  %-45s %s\n", ".exit", "Save and close the database");
  printf("  %-45s %s\n", ".constants", "Display storage constants");
  printf("  %-45s %s\n", ".stats", "Display database statistics");
  printf("  %-45s %s\n", ".pages", "Display individual page information");
  printf("  %-45s %s\n", ".tree", "Display the B+ tree structure");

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

static void print_tree(const Table* table) {
  if (table == NULL || table->pager == NULL) {
    printf("Error: Invalid table.\n");
    return;
  }

  const void* root_node = get_valid_root_leaf((Table*)table);

  if (root_node == NULL) {
    printf("Error: Invalid root leaf.\n");
    return;
  }

  uint32_t num_cells = leaf_node_num_cells(root_node);

  printf("\nB+ tree:\n");

  printf("- Leaf (page %" PRIu32 ", size %" PRIu32 ", root)\n",
         table->root_page_num, num_cells);

  for (uint32_t i = 0; i < num_cells; i++) {
    printf("  - %" PRIu32 "\n", leaf_node_key(root_node, i));
  }

  printf("\n");
}