#include "statement.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "cursor.h"
#include "row.h"
#include "table.h"

static PrepareResult prepare_insert(InputBuffer* input_buffer,
                                    Statement* statement) {
  char* keyword = strtok(input_buffer->buffer, " ");

  if (keyword == NULL || strcmp(keyword, "insert") != 0) {
    return PREPARE_UNRECOGNIZED_STATEMENT;
  }

  char* id_string = strtok(NULL, " ");

  char* username = strtok(NULL, " ");

  char* email = strtok(NULL, " ");

  char* extra = strtok(NULL, " ");

  if (id_string == NULL || username == NULL || email == NULL || extra != NULL) {
    return PREPARE_SYNTAX_ERROR;
  }

  errno = 0;
  char* end;
  long id = strtol(id_string, &end, 10);

  if (end == id_string || *end != '\0' || errno == ERANGE || id < 0 ||
      id > UINT32_MAX) {
    return PREPARE_INVALID_ID;
  }

  if (strlen(username) > COLUMN_USERNAME_SIZE ||
      strlen(email) > COLUMN_EMAIL_SIZE) {
    return PREPARE_STRING_TOO_LONG;
  }

  Row row = {0};

  row.id = (uint32_t)id;

  strcpy(row.username, username);

  strcpy(row.email, email);

  statement->type = STATEMENT_INSERT;
  statement->row_to_insert = row;

  return PREPARE_SUCCESS;
}

static PrepareResult prepare_delete(InputBuffer* input_buffer,
                                    Statement* statement) {
  char* keyword = strtok(input_buffer->buffer, " ");

  if (keyword == NULL || strcmp(keyword, "delete") != 0) {
    return PREPARE_UNRECOGNIZED_STATEMENT;
  }

  char* id_string = strtok(NULL, " ");

  char* extra = strtok(NULL, " ");

  if (id_string == NULL || extra != NULL) {
    return PREPARE_SYNTAX_ERROR;
  }

  errno = 0;
  char* end;
  long id = strtol(id_string, &end, 10);

  if (end == id_string || *end != '\0' || errno == ERANGE || id < 0 ||
      id > UINT32_MAX) {
    return PREPARE_INVALID_ID;
  }

  statement->id_to_delete = (uint32_t)id;

  statement->type = STATEMENT_DELETE;

  return PREPARE_SUCCESS;
}

static PrepareResult prepare_update(InputBuffer* input_buffer,
                                    Statement* statement) {
  char* keyword = strtok(input_buffer->buffer, " ");

  if (keyword == NULL || strcmp(keyword, "update") != 0) {
    return PREPARE_UNRECOGNIZED_STATEMENT;
  }

  char* id_string = strtok(NULL, " ");

  char* username = strtok(NULL, " ");

  char* email = strtok(NULL, " ");

  char* extra = strtok(NULL, " ");

  if (id_string == NULL || username == NULL || email == NULL || extra != NULL) {
    return PREPARE_SYNTAX_ERROR;
  }

  errno = 0;
  char* end;
  long id = strtol(id_string, &end, 10);

  if (end == id_string || *end != '\0' || errno == ERANGE || id < 0 ||
      id > UINT32_MAX) {
    return PREPARE_INVALID_ID;
  }

  if (strlen(username) > COLUMN_USERNAME_SIZE ||
      strlen(email) > COLUMN_EMAIL_SIZE) {
    return PREPARE_STRING_TOO_LONG;
  }

  Row row = {0};

  row.id = (uint32_t)id;

  strcpy(row.username, username);

  strcpy(row.email, email);

  statement->type = STATEMENT_UPDATE;
  statement->row_to_update = row;

  return PREPARE_SUCCESS;
}

static PrepareResult prepare_batch_set(InputBuffer* input_buffer,
                                       Statement* statement) {
  char* keyword = strtok(input_buffer->buffer, " ");

  if (keyword == NULL || strcmp(keyword, "batch_set") != 0) {
    return PREPARE_UNRECOGNIZED_STATEMENT;
  }

  char* id_string;
  char* username;
  char* email;

  BatchUpdate temp = {0};

  for (uint32_t i = 0; i < MAX_BATCH_SIZE + 1; i++) {
    id_string = strtok(NULL, " ");

    username = strtok(NULL, " ");

    email = strtok(NULL, " ");

    // Validate batch syntax and capacity
    if (id_string == NULL && username == NULL && email == NULL) {
      break;
    } else if (id_string == NULL || username == NULL || email == NULL) {
      return PREPARE_SYNTAX_ERROR;
    } else if (i == MAX_BATCH_SIZE) {
      return PREPARE_BATCH_TOO_LARGE;
    }

    errno = 0;
    char* end;
    long id = strtol(id_string, &end, 10);

    if (end == id_string || *end != '\0' || errno == ERANGE || id < 0 ||
        id > UINT32_MAX) {
      return PREPARE_INVALID_ID;
    }

    // Replace duplicate IDs within the batch
    for (uint32_t row_idx = 0; row_idx < temp.num_updates; row_idx++) {
      if (id == temp.rows[row_idx].id) {
        return PREPARE_DUPLICATE_ID;
      }
    }

    if (strlen(username) > COLUMN_USERNAME_SIZE ||
        strlen(email) > COLUMN_EMAIL_SIZE) {
      return PREPARE_STRING_TOO_LONG;
    }

    Row row = {0};

    row.id = (uint32_t)id;

    strcpy(row.username, username);

    strcpy(row.email, email);

    temp.rows[temp.num_updates++] = row;
  }

  if (temp.num_updates == 0) {
    return PREPARE_SYNTAX_ERROR;
  }

  // Commit the batch after successful validation
  statement->type = STATEMENT_BATCH_SET;
  statement->batch_to_update = temp;

  return PREPARE_SUCCESS;
}

// Insert a new row using a cursor positioned at the end.
// Return an execution error if insertion fails.
static ExecuteResult execute_insert(const Statement* statement, Table* table) {
  // Check whether the table is full
  if (table->num_rows >= TABLE_MAX_ROWS) {
    return EXECUTE_TABLE_FULL;
  }

  Cursor* cursor = table_end(table);

  if (cursor == NULL) {
    return EXECUTION_OUT_OF_MEMORY;
  }

  void* slot = cursor_value(cursor);

  // Handle storage access failure
  if (slot == NULL) {
    free_cursor(cursor);
    return EXECUTE_STORAGE_ERROR;
  }

  // Serialize the row into the slot
  serialize_row(&statement->row_to_insert, slot);

  table->num_rows++;

  free_cursor(cursor);

  return EXECUTE_SUCCESS;
}

// Delete the first row matching the specified ID using a cursor.
// Validate all affected rows before shifting data.
static ExecuteResult execute_select(Table* table) {
  Row row;

  Cursor* cursor = table_start(table);

  if (cursor == NULL) {
    return EXECUTION_OUT_OF_MEMORY;
  }

  while (!cursor->end_of_table) {
    const void* slot = cursor_value(cursor);

    if (slot == NULL) {
      free_cursor(cursor);
      return EXECUTE_STORAGE_ERROR;
    }

    deserialize_row(slot, &row);
    print_row(&row);

    cursor_advance(cursor);
  }

  free_cursor(cursor);

  return EXECUTE_SUCCESS;
}

static ExecuteResult execute_delete(const Statement* statement, Table* table) {
  // Obtain the id of deleting row
  uint32_t id = statement->id_to_delete;

  uint32_t delete_index = UINT32_MAX;

  Row row;

  Cursor* cursor = table_start(table);

  if (cursor == NULL) {
    return EXECUTION_OUT_OF_MEMORY;
  }

  while (!cursor->end_of_table) {
    const void* slot = cursor_value(cursor);

    if (slot == NULL) {
      free_cursor(cursor);
      return EXECUTE_STORAGE_ERROR;
    }

    deserialize_row(slot, &row);
    if (row.id == id) {
      delete_index = cursor->row_num;
      break;
    }

    cursor_advance(cursor);
  }

  if (delete_index == UINT32_MAX) {
    free_cursor(cursor);
    return EXECUTE_ROW_NOT_FOUND;
  }

  //
  // Shift all the rows back to 1 index
  //

  // Validation phase: Ensure all affected rows are accessible
  // before modifying any data.
  while (!cursor->end_of_table) {
    if (cursor_value(cursor) == NULL) {
      free_cursor(cursor);
      return EXECUTE_STORAGE_ERROR;
    }

    cursor_advance(cursor);
  }

  if (!cursor_seek(cursor, delete_index)) {
    free_cursor(cursor);
    return EXECUTE_STORAGE_ERROR;
  }

  // Commit phase: Shift subsequent rows one position to the left.
  // All required pages have already been loaded into the cache.
  while (cursor->row_num + 1 < table->num_rows) {
    void* destination = cursor_value(cursor);

    cursor_advance(cursor);

    const void* source = cursor_value(cursor);

    memmove(destination, source, ROW_SIZE);
  }

  // Decrease the row count after successful deletion.
  --table->num_rows;

  free_cursor(cursor);

  return EXECUTE_SUCCESS;
}

// Update the first row matching the specified ID
// Return an execution error if the operation fails.
static ExecuteResult execute_update(const Statement* statement, Table* table) {
  // Obtain the target row ID
  uint32_t id = (statement->row_to_update).id;
  uint32_t update_index = UINT32_MAX;

  Row row;

  Cursor* cursor = table_start(table);

  if (cursor == NULL) {
    return EXECUTION_OUT_OF_MEMORY;
  }

  while (!cursor->end_of_table) {
    const void* slot = cursor_value(cursor);

    if (slot == NULL) {
      free_cursor(cursor);
      return EXECUTE_STORAGE_ERROR;
    }
    deserialize_row(slot, &row);
    if (row.id == id) {
      update_index = cursor->row_num;
      break;
    }

    cursor_advance(cursor);
  }

  if (update_index == UINT32_MAX) {
    free_cursor(cursor);
    return EXECUTE_ROW_NOT_FOUND;
  }

  void* destination = cursor_value(cursor);

  if (destination == NULL) {
    free_cursor(cursor);
    return EXECUTE_STORAGE_ERROR;
  }

  serialize_row(&statement->row_to_update, destination);

  free_cursor(cursor);
  return EXECUTE_SUCCESS;
}

// Atomically update multiple rows using a cursor.
// Validate all target rows before modifying any data.
static ExecuteResult execute_batch_set(const Statement* statement,
                                       Table* table) {
  const BatchUpdate* batch = &statement->batch_to_update;

  uint32_t update_indices[MAX_BATCH_SIZE];

  Row row;

  Cursor* cursor = table_start(table);

  if (cursor == NULL) {
    return EXECUTION_OUT_OF_MEMORY;
  }

  // Validate all target IDs before modifying any rows.
  for (uint32_t update_idx = 0; update_idx < batch->num_updates; update_idx++) {
    uint32_t id = batch->rows[update_idx].id;

    uint32_t found_idx = UINT32_MAX;

    while (!cursor->end_of_table) {
      const void* slot = cursor_value(cursor);

      if (slot == NULL) {
        free_cursor(cursor);
        return EXECUTE_STORAGE_ERROR;
      }

      deserialize_row(slot, &row);
      if (row.id == id) {
        found_idx = cursor->row_num;
        break;
      }

      cursor_advance(cursor);
    }

    if (found_idx == UINT32_MAX) {
      free_cursor(cursor);
      return EXECUTE_ROW_NOT_FOUND;
    }

    update_indices[update_idx] = found_idx;

    if (!cursor_seek(cursor, 0)) {
      free_cursor(cursor);
      return EXECUTE_STORAGE_ERROR;
    }
  }

  // Commit all validated updates.
  for (uint32_t update_idx = 0; update_idx < batch->num_updates; update_idx++) {
    cursor_seek(cursor, update_indices[update_idx]);

    void* slot = cursor_value(cursor);

    serialize_row(&batch->rows[update_idx], slot);
  }

  free_cursor(cursor);

  return EXECUTE_SUCCESS;
}

PrepareResult prepare_statement(InputBuffer* input_buffer,
                                Statement* statement) {
  if (strncmp(input_buffer->buffer, "insert", 6) == 0) {
    return prepare_insert(input_buffer, statement);
  } else if (strcmp(input_buffer->buffer, "select") == 0) {
    statement->type = STATEMENT_SELECT;
  } else if (strncmp(input_buffer->buffer, "delete", 6) == 0) {
    return prepare_delete(input_buffer, statement);
  } else if (strncmp(input_buffer->buffer, "update", 6) == 0) {
    return prepare_update(input_buffer, statement);
  } else if (strncmp(input_buffer->buffer, "batch_set", 9) == 0) {
    return prepare_batch_set(input_buffer, statement);
  } else {
    return PREPARE_UNRECOGNIZED_STATEMENT;
  }

  return PREPARE_SUCCESS;
}

ExecuteResult execute_statement(const Statement* statement, Table* table) {
  switch (statement->type) {
    case STATEMENT_INSERT:
      print_row(&statement->row_to_insert);
      return execute_insert(statement, table);
    case STATEMENT_SELECT:
      return execute_select(table);
    case STATEMENT_DELETE:
      return execute_delete(statement, table);
    case STATEMENT_UPDATE:
      return execute_update(statement, table);
    case STATEMENT_BATCH_SET:
      return execute_batch_set(statement, table);
  }

  return EXECUTE_SUCCESS;
}