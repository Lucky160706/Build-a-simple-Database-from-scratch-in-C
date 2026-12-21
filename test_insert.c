#include "statement.h"
#include "table.h"
#include "row.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  Table *table = new_table();
  assert(table != NULL);

  Statement statement = {
    .type = STATEMENT_INSERT,
    .row_to_insert = {
      .id = 100,
      .username = "Alice",
      .email = "alice@email.com"
    }
  };

  // Test 1: Successful insertion.
  ExecuteResult result = execute_statement(&statement, table);

  assert(result == EXECUTE_SUCCESS);
  assert(table->num_rows == 1);
  assert(table->pages[0] != NULL);

  printf("Test 1 passed: Successful insertion.\n");

  // Test 2: Verify stored data.
  Row restored = {0};

  deserialize_row(row_slot(table, 0), &restored);

  assert(restored.id == 100);
  assert(strcmp(restored.username, "Alice") == 0);
  assert(strcmp(restored.email, "alice@email.com") == 0);

  printf("Test 2 passed: Correct stored data.\n");

  // Test 3: Fill the table.
  for (uint32_t i = 1; i < TABLE_MAX_ROWS; i++) {
    statement.row_to_insert.id = i;

    result = execute_statement(&statement, table);
    assert(result == EXECUTE_SUCCESS);
    assert(table->num_rows == i + 1);
  }

  assert(table->num_rows == TABLE_MAX_ROWS);

  printf("Test 3 passed: Fill table.\n");

  // Test 4: Insert into a full table.
  result = execute_statement(&statement, table);

  assert(result == EXECUTE_TABLE_FULL);
  assert(table->num_rows == TABLE_MAX_ROWS);

  printf("Test 4 passed: Capacity validation.\n");

  // Clean up.
  free_table(table);

  printf("All INSERT tests passed.\n");

  return 0;
}
