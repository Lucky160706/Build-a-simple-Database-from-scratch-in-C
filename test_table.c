#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "table.h"

int main(void) {
  Table* table = new_table();
  assert(table != NULL);

  // Test 1: Empty table.
  assert(table->num_rows == 0);
  assert(table->pages[0] == NULL);

  // Test 2: Lazy allocation.
  void* slot0 = row_slot(table, 0);
  assert(slot0 != NULL);
  assert(table->pages[0] != NULL);

  // Test 3: Reuse existing page.
  void* slot1 = row_slot(table, 1);
  assert(slot1 == (unsigned char*)slot0 + ROW_SIZE);

  // Test 4: Page boundary.
  void* slot13 = row_slot(table, 13);
  assert(slot13 != NULL);
  assert(slot13 == table->pages[1]);

  // Test 5: Invalid row index.
  assert(row_slot(table, TABLE_MAX_ROWS) == NULL);

  // Test 6: Serialize into the page.
  Row original = {.id = 100, .username = "Alice", .email = "alice@email.com"};

  serialize_row(&original, slot0);

  // Test 7: Deserialize from the page.
  Row restored = {0};

  deserialize_row(row_slot(table, 0), &restored);

  assert(restored.id == original.id);
  assert(strcmp(restored.username, original.username) == 0);
  assert(strcmp(restored.email, original.email) == 0);

  // Test 8: Addressing must not change row count.
  assert(table->num_rows == 0);

  free_table(table);
  free_table(NULL);

  printf("All table tests passed.\n");

  return 0;
}