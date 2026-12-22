#ifndef TABLE_H
#define TABLE_H

#include <stdint.h>

#include "pager.h"
#include "row.h"

#define ROWS_PER_PAGE (PAGE_SIZE / ROW_SIZE)

#define TABLE_MAX_ROWS (ROWS_PER_PAGE * TABLE_MAX_PAGES)

// Represents a database table organized as a B+ tree.
typedef struct {
  uint32_t num_rows;       // Total number of records across all leaf nodes.
  Pager* pager;            // Manages page allocation, caching, and disk I/O.
  uint32_t root_page_num;  // Zero-based logical page number of the root node.
} Table;

// Allocate a new Table and take ownership of the provided Pager.
// Return NULL on failure; ownership transfers only on success.
Table* new_table(Pager* pager);

// Release the Table and its owned Pager.
// Accept NULL without performing any operation.
void free_table(Table* table);

// Return a borrowed pointer to a serialized row slot.
// Return NULL if the row index is invalid or page retrieval fails.
void* row_slot(Table* table, uint32_t row_num);

// Retrieve and validate the root leaf node.
// Return NULL if the root is invalid.
void* get_valid_root_leaf(Table* table);

// Check whether the Table and its Pager exist.
bool is_valid_table(const Table* table);

#endif