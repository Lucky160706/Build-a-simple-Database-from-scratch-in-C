#include "db.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "btree.h"

// Validate the database root leaf and its stored row count.
//
// Parameters:
//   - table: The table whose root node is validated.
//
// Requires:
//   - table is NULL or points to a live, initialized Table.
//   - Any non-NULL Pager is initialized and valid.
//
// Modifies:
//   - Pager cache and file offset, if needed.
//
// Ensures:
//   - Returns true if all of the following conditions hold:
//       - The Table and its Pager are non-NULL.
//       - The root page exists and can be retrieved.
//       - validate_root_leaf(node) returns true.
//       - leaf_node_num_cells(node) == table->num_rows.
//   - Returns false otherwise.
static bool validate_database_root(Table* table) {
  if (table->root_page_num >= table->pager->num_pages) {
    return false;
  }

  void* node = get_page(table->pager, table->root_page_num);

  return validate_root_leaf(node) &&
         leaf_node_num_cells(node) == table->num_rows;
}

Table* db_open(const char* filename) {
  Pager* pager = pager_open(filename);

  if (pager == NULL) {
    fprintf(stderr, "Cannot allocate pager.\n");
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

  // Allocate the Table and transfer Pager ownership to it.
  Table* table = new_table(pager);

  if (table == NULL) {
    fprintf(stderr, "Cannot allocate table.\n");
    free_pager(pager);
    return NULL;
  }

  // Restore the row count from metadata
  table->num_rows = num_rows;

  // Initialize the root only when creating a new database
  if (pager->file_length == 0) {
    void* root_node = get_page(pager, table->root_page_num);

    if (root_node == NULL) {
      free_table(table);
      return NULL;
    }

    initialize_leaf_node(root_node);

    set_node_root(root_node, true);
  } else {
    // If the database is already existing.
    if (!validate_root_node(table)) {
      free_table(table);
      return NULL;
    }
  }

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