#ifndef TABLE_H
#define TABLE_H

#include <stdint.h>

#include "pager.h"
#include "row.h"

#define ROWS_PER_PAGE (PAGE_SIZE / ROW_SIZE)

#define TABLE_MAX_ROWS (ROWS_PER_PAGE * TABLE_MAX_PAGES)

// In-memory table with page-based storage
typedef struct {
  uint32_t num_rows;       // Total valid records
  Pager* pager;            // Manage database pages
  uint32_t root_page_num;  // Logical page number of the root node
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

#endif