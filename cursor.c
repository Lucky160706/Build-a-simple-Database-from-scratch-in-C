#include "cursor.h"

Cursor* table_start(Table* table) {
  if (table == NULL) {
    return NULL;
  }

  Cursor* cursor = (Cursor*)malloc(sizeof(Cursor));

  if (cursor == NULL) {
    return NULL;
  }

  cursor->table = table;
  cursor->row_num = 0;

  cursor->end_of_table = table->num_rows == 0;

  return cursor;
}

Cursor* table_end(Table* table) {
  if (table == NULL) {
    return NULL;
  }

  Cursor* cursor = (Cursor*)malloc(sizeof(Cursor));

  if (cursor == NULL) {
    return NULL;
  }

  cursor->table = table;
  cursor->row_num = table->num_rows;

  cursor->end_of_table = true;

  return cursor;
}

void* cursor_value(Cursor* cursor) {
  if (cursor == NULL) {
    return NULL;
  }

  return row_slot(cursor->table, cursor->row_num);
}

void cursor_advance(Cursor* cursor) {
  if (cursor == NULL || cursor->table == NULL) {
    return;
  }

  if (!cursor->end_of_table) {
    cursor->row_num++;

    if (cursor->row_num >= cursor->table->num_rows) {
      cursor->end_of_table = true;
    }
  }
}

bool cursor_seek(Cursor* cursor, uint32_t row_num) {
  if (cursor == NULL || cursor->table == NULL) {
    return false;
  }

  if (row_num > cursor->table->num_rows) {
    return false;
  }

  cursor->row_num = row_num;
  cursor->end_of_table = (row_num == cursor->table->num_rows);

  return true;
}

void free_cursor(Cursor* cursor) { free(cursor); }