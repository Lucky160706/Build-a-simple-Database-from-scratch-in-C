#ifndef STATEMENT_H
#define STATEMENT_H

#include "input_buffer.h"
#include "row.h"
#include "table.h"

#define MAX_BATCH_SIZE 100

typedef struct {
  uint32_t num_updates;      // Number of pending updates.
  Row rows[MAX_BATCH_SIZE];  // Rows containing new values.
} BatchUpdate;

typedef enum {
  PREPARE_SUCCESS,
  PREPARE_UNRECOGNIZED_STATEMENT,
  PREPARE_SYNTAX_ERROR,
  PREPARE_INVALID_ID,
  PREPARE_STRING_TOO_LONG,
  PREPARE_BATCH_TOO_LARGE,
  PREPARE_DUPLICATE_ID,
} PrepareResult;

typedef enum {
  STATEMENT_INSERT,
  STATEMENT_SELECT,
  STATEMENT_DELETE,
  STATEMENT_UPDATE,
  STATEMENT_BATCH_SET,
} StatementType;

typedef enum {
  EXECUTE_SUCCESS,
  EXECUTE_TABLE_FULL,
  EXECUTION_OUT_OF_MEMORY,
  EXECUTE_ROW_NOT_FOUND,
  EXECUTE_STORAGE_ERROR,
  EXECUTE_DUPLICATE_KEY,
} ExecuteResult;

typedef struct {
  StatementType type;
  Row row_to_insert;
  uint32_t id_to_delete;
  Row row_to_update;
  BatchUpdate batch_to_update;
} Statement;

PrepareResult prepare_statement(InputBuffer* input_buffer,
                                Statement* statement);

ExecuteResult execute_statement(const Statement* statement, Table* table);

#endif