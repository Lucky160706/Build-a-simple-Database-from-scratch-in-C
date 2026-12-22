#include <stdio.h>
#include <stdlib.h>

#include "db.h"
#include "input_buffer.h"
#include "meta_command.h"
#include "statement.h"
#include "table.h"

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <database_file>\n", argv[0]);
    return EXIT_FAILURE;
  }

  const char* filename = argv[1];

  InputBuffer* input_buffer = new_input_buffer();

  if (input_buffer == NULL) {
    fprintf(stderr, "Failure to allocate input buffer\n");
    return EXIT_FAILURE;
  }

  Table* table = db_open(filename);

  if (table == NULL) {
    close_input_buffer(input_buffer);
    fprintf(stderr, "Failure to allocate database '%s'.\n", filename);
    return EXIT_FAILURE;
  }

  int status = EXIT_SUCCESS;

  bool running = true;

  while (running) {
    print_prompt();

    if (!read_input(input_buffer)) {
      if (ferror(stdin) || !feof(stdin)) {
        fprintf(stderr, "Failed to read input.\n");
        status = EXIT_FAILURE;
      }
      break;
    }

    if (input_buffer->buffer[0] == '.') {
      MetaCommandResult meta_result = do_meta_command(input_buffer, table);

      switch (meta_result) {
        case META_COMMAND_SUCCESS:  // keep this for supporting .help,
                                    // .constants command in future
          break;
        case META_COMMAND_UNRECOGNIZED_COMMAND:
          printf("Unrecognized command '%s'.\n", input_buffer->buffer);
          break;
        case (META_COMMAND_EXIT):
          running = false;
          break;
      }
      continue;
    }

    Statement statement;

    switch (prepare_statement(input_buffer, &statement)) {
      case PREPARE_SUCCESS:
        break;
      case PREPARE_UNRECOGNIZED_STATEMENT:
        printf("Unrecognized keyword at start of '%s'.\n",
               input_buffer->buffer);
        continue;
      case PREPARE_SYNTAX_ERROR:
        printf("Syntax error. Could not parse statement.\n");
        continue;
      case PREPARE_INVALID_ID:
        printf("Invalid ID.\n");
        continue;
      case PREPARE_STRING_TOO_LONG:
        printf("String is too long.\n");
        continue;
      case PREPARE_BATCH_TOO_LARGE:
        printf("Batch exceeds maximum size of %d updates.\n", MAX_BATCH_SIZE);
        continue;
      case PREPARE_DUPLICATE_ID:
        printf("Duplicate ID in batch.\n");
        continue;
    }

    // Execute the prepared statement
    switch (execute_statement(&statement, table)) {
      case EXECUTE_SUCCESS:
        printf("Executed.\n");
        break;
      case EXECUTE_TABLE_FULL:
        printf("Error: Table full.\n");
        break;
      case EXECUTION_OUT_OF_MEMORY:
        printf("Error: Out of memory.\n");
        break;
      case EXECUTE_ROW_NOT_FOUND:
        printf("Error: Row not found.\n");
        break;
      case EXECUTE_STORAGE_ERROR:
        fprintf(stderr, "Error: Failed to access database storage.\n");
        break;
      case EXECUTE_DUPLICATE_KEY:
        fprintf(stderr, "Error: Duplicate key.\n");
        break;
    }
  }

  close_input_buffer(input_buffer);
  if (!db_close(table)) {
    fprintf(stderr, "Failed to persist database.\n");
    status = EXIT_FAILURE;
  }

  return status;
}
