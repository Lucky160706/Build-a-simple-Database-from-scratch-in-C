#include "statement.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "btree.h"
#include "cursor.h"
#include "row.h"
#include "table.h"

static PrepareResult prepare_insert(InputBuffer* input_buffer,
                                    Statement* statement);

static PrepareResult prepare_delete(InputBuffer* input_buffer,
                                    Statement* statement);

static PrepareResult prepare_update(InputBuffer* input_buffer,
                                    Statement* statement);

static PrepareResult prepare_batch_set(InputBuffer* input_buffer,
                                       Statement* statement);

// Insert the row into the leaf node in sorted key order.
// Return an execution error if insertion fails.
static ExecuteResult execute_insert(const Statement* statement, Table* table);

// Traverse the B+ tree and print all stored records.
static ExecuteResult execute_select(Table* table);

// Delete an existing record using its primary key.
// Return EXECUTE_ROW_NOT_FOUND if the key does not exist.
static ExecuteResult execute_delete(const Statement* statement, Table* table);

// Update an existing record using its primary key.
// Return EXECUTE_ROW_NOT_FOUND if the key does not exist.
static ExecuteResult execute_update(const Statement* statement, Table* table);

// Atomically update multiple rows using binary search.
// Validate all target keys before modifying any records.
static ExecuteResult execute_batch_set(const Statement* statement,
                                       Table* table);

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

// Insert the row into the leaf node in sorted key order.
// Return an execution error if insertion fails.
static ExecuteResult execute_insert(const Statement* statement, Table* table) {
  if (statement == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  const Row* row = &statement->row_to_insert;

  Cursor* cursor = table_find(table, row->id);

  if (cursor == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  void* node = get_page(table->pager, cursor->page_num);

  if (node == NULL) {
    free_cursor(cursor);
    return EXECUTE_STORAGE_ERROR;
  }

  LeafInsertResult result = leaf_node_insert_at(node, cursor->cell_num, row);

  free_cursor(cursor);

  switch (result) {
    case LEAF_INSERT_SUCCESS:
      ++table->num_rows;
      return EXECUTE_SUCCESS;

    case LEAF_INSERT_DUPLICATE_KEY:
      return EXECUTE_DUPLICATE_KEY;

    case LEAF_INSERT_FULL:
      return EXECUTE_TABLE_FULL;

    case LEAF_INSERT_INVALID:
      return EXECUTE_STORAGE_ERROR;
  }

  return EXECUTE_STORAGE_ERROR;
}

// Traverse the B+ tree and print all stored records.
static ExecuteResult execute_select(Table* table) {
  Row row;

  Cursor* cursor = table_start(table);

  if (cursor == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  while (!cursor->end_of_table) {
    const void* slot = cursor_value(cursor);

    if (slot == NULL) {
      free_cursor(cursor);
      return EXECUTE_STORAGE_ERROR;
    }

    deserialize_row(slot, &row);
    print_row(&row);

    if (!cursor_advance(cursor)) {
      free_cursor(cursor);
      return EXECUTE_STORAGE_ERROR;
    }
  }

  free_cursor(cursor);

  return EXECUTE_SUCCESS;
}

// Delete an existing record using its primary key.
// Return EXECUTE_ROW_NOT_FOUND if the key does not exist.
static ExecuteResult execute_delete(const Statement* statement, Table* table) {
  if (statement == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  void* node = get_valid_root_leaf(table);

  if (node == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  // Retrieve the target key.
  uint32_t key = statement->id_to_delete;

  if (!leaf_node_delete(node, key)) {
    return EXECUTE_ROW_NOT_FOUND;
  }

  // Decrease the row count after successful deletion.
  --table->num_rows;

  return EXECUTE_SUCCESS;
}

// Update an existing record using its primary key.
// Return EXECUTE_ROW_NOT_FOUND if the key does not exist.
static ExecuteResult execute_update(const Statement* statement, Table* table) {
  // Obtain the target row ID

  if (statement == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  void* root_node = get_valid_root_leaf(table);

  // Ensure the root page contains a valid leaf node.
  if (root_node == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  uint32_t key = (statement->row_to_update).id;

  uint32_t cell_num = leaf_node_find_exact(root_node, key);

  // Reject updates when the target key does not exist.
  if (cell_num == INVALID_CELL_NUM) {
    return EXECUTE_ROW_NOT_FOUND;
  }

  void* dest = leaf_node_value(root_node, cell_num);

  serialize_row(&statement->row_to_update, dest);

  return EXECUTE_SUCCESS;
}

static ExecuteResult execute_batch_set(const Statement* statement,
                                       Table* table) {
  if (statement == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  const BatchUpdate* batch = &statement->batch_to_update;

  // Reject invalid batch sizes.
  if (batch->num_updates == 0 || batch->num_updates > MAX_BATCH_SIZE) {
    return EXECUTE_STORAGE_ERROR;
  }

  uint32_t update_indices[MAX_BATCH_SIZE];

  void* root_node = get_valid_root_leaf(table);

  if (root_node == NULL) {
    return EXECUTE_STORAGE_ERROR;
  }

  // Validate all target IDs before modifying any rows.
  for (uint32_t update_idx = 0; update_idx < batch->num_updates; update_idx++) {
    uint32_t key = batch->rows[update_idx].id;

    uint32_t cell_num = leaf_node_find_exact(root_node, key);

    // Reject the entire batch if any target key is missing.
    if (cell_num == INVALID_CELL_NUM) {
      return EXECUTE_ROW_NOT_FOUND;
    }

    update_indices[update_idx] = cell_num;
  }

  // Commit all validated updates.
  for (uint32_t update_idx = 0; update_idx < batch->num_updates; update_idx++) {
    void* dest = leaf_node_value(root_node, update_indices[update_idx]);

    serialize_row(&batch->rows[update_idx], dest);
  }

  return EXECUTE_SUCCESS;
}