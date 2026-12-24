#ifndef TABLE_H
#define TABLE_H

#include <stdint.h>

#include "pager.h"
#include "row.h"

// -----------------------------------------------------------------------------
// Table Capacity
// -----------------------------------------------------------------------------

#define ROWS_PER_PAGE (PAGE_SIZE / ROW_SIZE)

#define TABLE_MAX_ROWS (ROWS_PER_PAGE * TABLE_MAX_PAGES)

// -----------------------------------------------------------------------------
// Table Representation
// -----------------------------------------------------------------------------

// Represents a database table organized as a B+ tree.
typedef struct {
  uint32_t num_rows;       // Total number of records across all leaf nodes.
  Pager* pager;            // Manages page allocation, caching, and disk I/O.
  uint32_t root_page_num;  // Zero-based logical page number of the root node.
} Table;

// -----------------------------------------------------------------------------
// Table Lifecycle
// -----------------------------------------------------------------------------

// Create a new Table using the given Pager.
//
// Parameters:
//   - pager: The pager managing the table's pages.
//
// Requires:
//   - pager is NULL or points to a valid Pager.
//
// Modifies:
//   - Allocates a new Table on success.
//
// Ensures:
//   - Returns a newly allocated Table with:
//       - num_rows == 0.
//       - root_page_num == 0.
//       - table->pager == pager.
//   - The Table takes ownership of pager on success.
//   - Returns NULL if pager is NULL or allocation fails.
Table* new_table(Pager* pager);

// Release the given Table and its Pager.
//
// Parameters:
//   - table: The table to release.
//
// Requires:
//   - table is NULL or points to a live Table created by new_table().
//
// Modifies:
//   - Releases the Table and its owned Pager.
//
// Ensures:
//   - All resources owned by the Table are released, including its owned Pager.
//   - Does nothing if table is NULL.
void free_table(Table* table);

// -----------------------------------------------------------------------------
// Root Node Retrieval
// -----------------------------------------------------------------------------

// Retrieve and validate the table's root node.
//
// Parameters:
//   - table: The table whose root node is retrieved.
//
// Requires:
//   - table is NULL or points to a live Table.
//   - Any non-NULL pager points to a valid Pager.
//
// Modifies:
//   - Pager cache, if needed.
//
// Ensures:
//   - Returns a borrowed pointer to a locally valid root node,
//     either a leaf node or an internal node.
//   - Returns NULL if the table, root page number, or root node
//     is invalid, or if page retrieval fails.
void* get_valid_root_node(Table* table);

// Retrieve and validate the table's root leaf node.
//
// Parameters:
//   - table: The table whose root leaf is retrieved.
//
// Requires:
//   - table is NULL or points to a live Table.
//   - Any non-NULL pager points to a valid Pager.
//
// Modifies:
//   - Pager cache, if needed.
//
// Ensures:
//   - Returns a borrowed pointer to the root leaf satisfying
//     validate_root_leaf().
//   - Returns NULL if:
//       - The table or its Pager is NULL.
//       - The root page number is out of range.
//       - Page retrieval fails.
//       - Root leaf validation fails.
void* get_valid_root_leaf(Table* table);

// -----------------------------------------------------------------------------
// Flat Row Access
// -----------------------------------------------------------------------------

// Return a pointer to a row slot in the flat page layout.
//
// Parameters:
//   - table: The table containing the row slot.
//   - row_num: Zero-based row slot index.
//
// Requires:
//   - table is NULL or points to a live Table with a valid Pager.
//
// Modifies:
//   - Pager state if a page is loaded or allocated.
//
// Ensures:
//   - Returns a writable borrowed pointer to the specified row slot.
//   - Returns NULL if table is NULL, row_num is out of range,
//     or page retrieval fails.
void* row_slot(Table* table, uint32_t row_num);

// -----------------------------------------------------------------------------
// Table Validation
// -----------------------------------------------------------------------------

// Validate the basic structure of the given Table.
//
// Parameters:
//   - table: The table to validate.
//
// Requires:
//   - table is NULL or points to a readable, initialized Table.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns true if table and table->pager are non-NULL.
//   - Returns false otherwise.
bool is_valid_table(const Table* table);

#endif