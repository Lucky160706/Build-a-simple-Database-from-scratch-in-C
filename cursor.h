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
// Return NULL on failure.
Cursor* table_start(Table* table);

// Create a Cursor pointing one position past the last record.
// Return NULL on failure.
Cursor* table_end(Table* table);

// Find the first position whose key is greater than or equal to key.
// Return a cursor pointing to the insertion position,
// or NULL if the search fails.
Cursor* table_find(Table* table, uint32_t key);

// Find an existing record by its primary key.
// Return an owned cursor, or NULL if the key is absent or search fails.
Cursor* table_find_exact(Table* table, uint32_t key);

// Return a borrowed pointer to the serialized row at the Cursor.
// Return NULL if the Cursor does not reference a valid record.
void* cursor_value(Cursor* cursor);

// Advance the Cursor to the next record.
// Return true on success, or false on failure.
bool cursor_advance(Cursor* cursor);

// Move the Cursor to a specified page and cell position.
// Return true on success, or false on failure.
bool cursor_seek(Cursor* cursor, uint32_t page_num, uint32_t cell_num);

// Release the Cursor without freeing its Table.
void free_cursor(Cursor* cursor);

#endif  // cursor.h