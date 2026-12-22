#include <assert.h>
#include <stdio.h>

#include "btree.h"
#include "cursor.h"
#include "db.h"
#include "pager.h"
#include "row.h"

// Populate the root leaf with three sorted records.
static void populate_root(Table* table) {
  void* root_node = get_page(table->pager, table->root_page_num);
  assert(root_node != NULL);

  Row rows[] = {{100, "Adam", "adam@gmail.com"},
                {200, "Bob", "bob@gmail.com"},
                {300, "Charlie", "charlie@gmail.com"}};

  for (uint32_t i = 0; i < 3; i++) {
    set_leaf_node_key(root_node, i, rows[i].id);
    serialize_row(&rows[i], leaf_node_value(root_node, i));
  }

  set_leaf_node_num_cells(root_node, 3);
  table->num_rows = 3;
}

// Verify that the Cursor points to the expected record.
static void assert_row_id(Cursor* cursor, uint32_t expected_id) {
  const void* slot = cursor_value(cursor);
  assert(slot != NULL);

  Row row;
  deserialize_row(slot, &row);

  assert(row.id == expected_id);
}

// Verify the Cursor's current position and EOF state.
static void assert_position(const Cursor* cursor, uint32_t page_num,
                            uint32_t cell_num, bool end_of_table) {
  assert(cursor != NULL);
  assert(cursor->page_num == page_num);
  assert(cursor->cell_num == cell_num);
  assert(cursor->end_of_table == end_of_table);
}

// Test Cursor operations on a populated root leaf.
static void test_populated_table(void) {
  remove("cursor_test.db");

  Table* table = db_open("cursor_test.db");
  assert(table != NULL);

  populate_root(table);

  uint32_t root = table->root_page_num;

  // Test 1: table_start()
  Cursor* cursor = table_start(table);
  assert_position(cursor, root, 0, false);
  assert_row_id(cursor, 100);

  printf("[PASS] table_start()\n");

  // Test 2: cursor_advance()
  assert(cursor_advance(cursor));
  assert_position(cursor, root, 1, false);
  assert_row_id(cursor, 200);

  printf("[PASS] cursor_advance()\n");

  // Test 3: cursor_seek()
  assert(cursor_seek(cursor, root, 2));
  assert_position(cursor, root, 2, false);
  assert_row_id(cursor, 300);

  printf("[PASS] cursor_seek()\n");

  // Test 4: Advance to EOF.
  assert(cursor_advance(cursor));
  assert_position(cursor, root, 3, true);
  assert(cursor_value(cursor) == NULL);

  printf("[PASS] Advance to EOF\n");

  // Test 5: Advance when already at EOF.
  assert(cursor_advance(cursor));
  assert_position(cursor, root, 3, true);

  printf("[PASS] Advance at EOF\n");

  // Test 6: Seek to an invalid cell.
  assert(!cursor_seek(cursor, root, 4));
  assert_position(cursor, root, 3, true);

  printf("[PASS] Invalid cell rejection\n");

  // Test 7: Seek to an invalid page.
  assert(!cursor_seek(cursor, root + 1, 0));
  assert_position(cursor, root, 3, true);

  printf("[PASS] Invalid page rejection\n");

  // Test 8: Seek back from EOF.
  assert(cursor_seek(cursor, root, 0));
  assert_position(cursor, root, 0, false);
  assert_row_id(cursor, 100);

  printf("[PASS] Seek back from EOF\n");

  // Test 9: Seek directly to EOF.
  assert(cursor_seek(cursor, root, 3));
  assert_position(cursor, root, 3, true);

  printf("[PASS] Seek directly to EOF\n");

  // Test 10: table_end()
  Cursor* end_cursor = table_end(table);
  assert_position(end_cursor, root, 3, true);
  assert(cursor_value(end_cursor) == NULL);

  printf("[PASS] table_end()\n");

  // Release resources.
  free_cursor(cursor);
  free_cursor(end_cursor);

  assert(db_close(table));
}

// Test Cursor operations on an empty root leaf.
static void test_empty_table(void) {
  remove("cursor_empty.db");

  Table* table = db_open("cursor_empty.db");
  assert(table != NULL);

  uint32_t root = table->root_page_num;

  Cursor* start = table_start(table);
  Cursor* end = table_end(table);

  assert_position(start, root, 0, true);
  assert_position(end, root, 0, true);

  assert(cursor_value(start) == NULL);
  assert(cursor_value(end) == NULL);

  assert(cursor_advance(start));
  assert_position(start, root, 0, true);

  assert(cursor_seek(start, root, 0));
  assert(!cursor_seek(start, root, 1));

  assert_position(start, root, 0, true);

  free_cursor(start);
  free_cursor(end);

  assert(db_close(table));

  printf("[PASS] Empty table operations\n");
}

// Test public Cursor functions with NULL arguments.
static void test_null_arguments(void) {
  assert(table_start(NULL) == NULL);
  assert(table_end(NULL) == NULL);
  assert(cursor_value(NULL) == NULL);
  assert(!cursor_advance(NULL));
  assert(!cursor_seek(NULL, 0, 0));

  free_cursor(NULL);

  printf("[PASS] NULL argument handling\n");
}

// Verify that records remain accessible after reopening.
static void test_persistence(void) {
  Table* table = db_open("cursor_test.db");
  assert(table != NULL);
  assert(table->num_rows == 3);

  Cursor* cursor = table_start(table);
  assert(cursor != NULL);

  uint32_t expected_ids[] = {100, 200, 300};

  for (uint32_t i = 0; i < 3; i++) {
    assert(!cursor->end_of_table);
    assert_row_id(cursor, expected_ids[i]);
    assert(cursor_advance(cursor));
  }

  assert(cursor->end_of_table);

  free_cursor(cursor);
  assert(db_close(table));

  printf("[PASS] Cursor persistence\n");
}

// Run all Cursor tests and remove temporary database files.
int main(void) {
  printf("Running Cursor tests...\n\n");

  test_populated_table();
  test_empty_table();
  test_null_arguments();
  test_persistence();

  remove("cursor_test.db");
  remove("cursor_empty.db");

  printf("\nAll Cursor tests passed!\n");

  return 0;
}