#ifndef CURSOR_H
#define CURSOR_H

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "table.h"

typedef struct {
  Table* table;       // Point to the associated table
  uint32_t row_num;   // Current logical row index
  bool end_of_table;  // Whether the cursor has reached the end
} Cursor;

// Create a cursor positioned at the beginning of the table.
Cursor* table_start(Table* table);

// Create a cursor positioned after the last valid row.
Cursor* table_end(Table* table);

// Return a borrowed pointer to the current row's storage,
// or NULL on failure.
void* cursor_value(Cursor* cursor);

// Advance the cursor to the next row.
void cursor_advance(Cursor* cursor);

// Reposition the cursor at the specified logical row.
// Return false if the requested position is invalid.
bool cursor_seek(Cursor* cursor, uint32_t row_num);

// Release the cursor without freeing the associated table.
void free_cursor(Cursor* cursor);

#endif  // cursor.h