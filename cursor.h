#ifndef CURSOR_H
#define CURSOR_H

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "table.h"

typedef struct {
  Table* table;       // Point to the associated table
  uint32_t page_num;  // Logical page containing the current node
  uint32_t cell_num;  // Cell index within the current node
  bool end_of_table;  // Whether the cursor has reached the end
} Cursor;

// Create a Cursor pointing to the first record in the table.
//
// Parameters:
//   - table: The table to traverse.
//
// Requires:
//   - table points to a valid Table.
//
// Modifies:
//   - Pager cache, if needed.
//
// Ensures:
//   - Returns a newly allocated cursor pointing to the first record.
//   - If the table is empty, the cursor is marked as end_of_table.
//   - Returns NULL on failure.
//   - The caller is responsible for freeing the returned cursor.
Cursor* table_start(Table* table);

// Create a cursor pointing past the last record in the table.
//
// Parameters:
//   - table: The table to traverse.
//
// Requires:
//   - table points to a valid Table.
//
// Modifies:
//   - Pager cache, if needed.
//
// Ensures:
//   - Returns a newly allocated cursor pointing one position
//     past the last record.
//   - The cursor is marked as end_of_table.
//   - Returns NULL on failure.
//   - The caller is responsible for freeing the returned cursor.
Cursor* table_end(Table* table);

// Find the insertion position of the given record ID in the B+ tree.
// Parameters:
//   - table: The table to search.
//   - key: The target primary key.
//
// Requires:
//   - table points to a valid Table.
//
// Modifies:
//   - Pager cache, if needed.
//
// Ensures:
//   - Returns a newly allocated cursor pointing to the first
//     record whose key is >= key, or its insertion position.
//   - Returns NULL on failure.
Cursor* table_find(Table* table, uint32_t key);

// Find an existing record by its primary key.
//
// Parameters:
//   - table: The table to search.
//   - key: The target primary key.
//
// Requires:
//   - table points to a valid Table.
//
// Modifies:
//   - Pager cache, if needed.
//
// Ensures:
//   - Returns a newly allocated cursor pointing to the matching record.
//   - Returns NULL if the key is not found or the search fails.
//   - The caller is responsible for freeing the returned cursor.
Cursor* table_find_exact(Table* table, uint32_t key);

// Retrieve the serialized row at the current cursor position.
//
// Parameters:
//   - cursor: The cursor referencing the record.
//
// Requires:
//   - cursor points to a live Cursor.
//
// Modifies:
//   - Pager cache, if needed.
//
// Ensures:
//   - Returns a borrowed pointer to the serialized row.
//   - Returns NULL if the cursor does not reference a valid record
//     or the page cannot be retrieved.
void* cursor_value(Cursor* cursor);

// Advance the cursor to the next record.
//
// Parameters:
//   - cursor: The cursor to advance.
//
// Requires:
//   - cursor points to a valid Cursor.
//
// Modifies:
//   - The cursor position and Pager cache, if needed.
//
// Ensures:
//   - Returns true if the cursor advances successfully.
//       - Marks the cursor as end_of_table when it passes the last record.
//   - Returns false on failure.
bool cursor_advance(Cursor* cursor);

// Move the Cursor to a specified leaf position.
// Parameters:
//   - cursor: The cursor to move.
//   - page_num: Logical page number of the target leaf.
//   - cell_num: Zero-based index of the target cell.
//
// Requires:
//   - cursor points to a valid Cursor.
//
// Modifies:
//   - The cursor position and Pager cache, if needed.
//
// Ensures:
//   - Returns true if the cursor moves to the specified position.
//       - Updates end_of_table to reflect the new position.
//   - Returns false on failure.
bool cursor_seek(Cursor* cursor, uint32_t page_num, uint32_t cell_num);

// Release the given cursor.
//
// Parameters:
//   - cursor: The cursor to release.
//
// Requires:
//   - cursor is NULL or points to a live, heap-allocated Cursor.
//
// Modifies:
//   - Releases the memory owned by cursor.
//
// Ensures:
//   - The associated Table and its pages remain unchanged.
//   - Does nothing if cursor is NULL.
void free_cursor(Cursor* cursor);

#endif  // cursor.h