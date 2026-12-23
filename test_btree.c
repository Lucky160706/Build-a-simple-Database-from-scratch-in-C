// Unit tests for B+ tree leaf operations, sibling links, and splitting.
// Build without NDEBUG so assertions and test operations remain enabled.
#include <assert.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "btree.h"
#include "pager.h"
#include "row.h"
#include "table.h"

#ifdef NDEBUG
#error "Build test_btree.c without NDEBUG"
#endif

typedef struct {
  uint32_t key;
  uint32_t expected_lower_bound;
  uint32_t expected_exact;
} SearchTestCase;

typedef void (*TestFunction)(void);

typedef struct {
  const char* name;
  TestFunction run;
} TestCase;

// -----------------------------------------------------------------------------
// Shared test helpers
// -----------------------------------------------------------------------------

// Verify the key and serialized Row at a specified cell.
static void assert_cell(void* node, uint32_t cell_num, const Row* expected) {
  assert(leaf_node_key(node, cell_num) == expected->id);

  Row actual;
  deserialize_row(leaf_node_value(node, cell_num), &actual);

  assert(actual.id == expected->id);
  assert(strcmp(actual.username, expected->username) == 0);
  assert(strcmp(actual.email, expected->email) == 0);
}

// Construct a deterministic record for a given key.
static Row make_test_row(uint32_t key) {
  Row row = {0};
  row.id = key;
  snprintf(row.username, sizeof(row.username), "user%" PRIu32, key);
  snprintf(row.email, sizeof(row.email), "user%" PRIu32 "@test.com", key);
  return row;
}

// Initialize a leaf node with four sorted records.
static void populate_search_node(void* node) {
  initialize_leaf_node(node);

  Row rows[] = {{100, "Adam", "adam@gmail.com"},
                {300, "Bob", "bob@gmail.com"},
                {500, "Charlie", "charlie@gmail.com"},
                {700, "David", "david@gmail.com"}};

  for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
    assert(leaf_node_insert(node, &rows[i]) == LEAF_INSERT_SUCCESS);
  }
}

// Populate a leaf with sequential keys: 100, 200, 300, ...
static void populate_delete_node(void* node, uint32_t num_cells) {
  initialize_leaf_node(node);
  for (uint32_t i = 0; i < num_cells; i++) {
    Row row = make_test_row((i + 1) * 100);
    assert(leaf_node_insert(node, &row) == LEAF_INSERT_SUCCESS);
  }
}

// Verify the cell count and all remaining records.
static void assert_delete_keys(void* node, const uint32_t* expected_keys,
                               uint32_t expected_count) {
  assert(leaf_node_num_cells(node) == expected_count);
  for (uint32_t i = 0; i < expected_count; i++) {
    Row expected = make_test_row(expected_keys[i]);
    assert_cell(node, i, &expected);
  }
}

// -----------------------------------------------------------------------------
// Insertion tests
// -----------------------------------------------------------------------------

// Verify insertion into an empty leaf node.
static void test_empty_leaf_insert(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row row = {100, "Adam", "adam@gmail.com"};

  assert(leaf_node_num_cells(node) == 0);
  assert(leaf_node_insert(node, &row) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_num_cells(node) == 1);

  assert_cell(node, 0, &row);
}

// Verify sorted insertion at the beginning, middle, and end.
static void test_sorted_insert(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row rows[] = {{300, "Charlie", "charlie@gmail.com"},
                {100, "Adam", "adam@gmail.com"},
                {500, "Evan", "evan@gmail.com"},
                {200, "Bob", "bob@gmail.com"},
                {400, "David", "david@gmail.com"}};

  for (uint32_t i = 0; i < 5; i++) {
    assert(leaf_node_insert(node, &rows[i]) == LEAF_INSERT_SUCCESS);
    assert(leaf_node_num_cells(node) == i + 1);

    // Verify sorted order after every insertion.
    for (uint32_t j = 1; j <= i; j++) {
      assert(leaf_node_key(node, j - 1) < leaf_node_key(node, j));
    }
  }

  const uint32_t expected_indices[] = {1, 3, 0, 4, 2};

  // Verify that keys and Rows remain correctly associated.
  for (uint32_t i = 0; i < 5; i++) {
    assert_cell(node, i, &rows[expected_indices[i]]);
  }
}

// Verify that duplicate keys are rejected without modifying the node.
static void test_duplicate_key(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row original = {100, "Adam", "adam@gmail.com"};
  Row duplicate = {100, "Bob", "bob@gmail.com"};

  assert(leaf_node_insert(node, &original) == LEAF_INSERT_SUCCESS);

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  assert(leaf_node_insert(node, &duplicate) == LEAF_INSERT_DUPLICATE_KEY);
  assert(leaf_node_num_cells(node) == 1);

  // Verify that no bytes were modified.
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  assert_cell(node, 0, &original);
}

// Verify that insertion into a full leaf is rejected.
static void test_full_leaf(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  // Insert in descending order to exercise cell shifting.
  for (uint32_t i = LEAF_NODE_MAX_CELLS; i > 0; i--) {
    Row row = {i, "User", "user@gmail.com"};

    assert(leaf_node_insert(node, &row) == LEAF_INSERT_SUCCESS);
  }

  assert(leaf_node_num_cells(node) == LEAF_NODE_MAX_CELLS);

  // Verify that all keys and records are preserved.
  for (uint32_t i = 0; i < LEAF_NODE_MAX_CELLS; i++) {
    Row expected = {i + 1, "User", "user@gmail.com"};

    assert_cell(node, i, &expected);
  }

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  Row extra = {999, "Extra", "extra@gmail.com"};

  // A duplicate key takes priority even when the leaf is full.
  Row duplicate = {1, "Other", "other@gmail.com"};
  assert(leaf_node_insert(node, &duplicate) == LEAF_INSERT_DUPLICATE_KEY);
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  assert(leaf_node_insert(node, &extra) == LEAF_INSERT_FULL);
  assert(leaf_node_num_cells(node) == LEAF_NODE_MAX_CELLS);
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);
}

// Verify that a deleted key left in an unused slot cannot block an append.
static void test_append_after_delete(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);
  Row first = make_test_row(100);
  Row last = make_test_row(200);
  Row replacement = make_test_row(300);

  assert(leaf_node_insert(node, &first) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_insert(node, &last) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_delete(node, last.id));
  assert(leaf_node_insert(node, &replacement) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_num_cells(node) == 2);
  assert_cell(node, 0, &first);
  assert_cell(node, 1, &replacement);
}

// Check both neighbors and reject invalid positions without changing the page.
static void test_insert_at_position(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);
  Row first = make_test_row(100);
  Row middle = make_test_row(200);
  Row last = make_test_row(300);

  assert(leaf_node_insert_at(node, 0, &first) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_insert_at(node, 1, &last) == LEAF_INSERT_SUCCESS);

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);
  assert(leaf_node_insert_at(node, 3, &middle) == LEAF_INSERT_INVALID);
  assert(leaf_node_insert_at(node, 0, &middle) == LEAF_INSERT_INVALID);
  assert(leaf_node_insert_at(node, 2, &middle) == LEAF_INSERT_INVALID);
  assert(leaf_node_insert_at(node, 1, &first) == LEAF_INSERT_DUPLICATE_KEY);
  assert(leaf_node_insert_at(node, 1, &last) == LEAF_INSERT_DUPLICATE_KEY);
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  assert(leaf_node_insert_at(node, 1, &middle) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_num_cells(node) == 3);
  assert_cell(node, 0, &first);
  assert_cell(node, 1, &middle);
  assert_cell(node, 2, &last);
}

// Verify insertion of minimum and maximum uint32_t keys.
static void test_boundary_keys(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row maximum = {UINT32_MAX, "Max", "max@gmail.com"};
  Row minimum = {0, "Min", "min@gmail.com"};

  assert(leaf_node_insert(node, &maximum) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_insert(node, &minimum) == LEAF_INSERT_SUCCESS);

  assert(leaf_node_num_cells(node) == 2);

  assert_cell(node, 0, &minimum);
  assert_cell(node, 1, &maximum);
}

// Verify that invalid arguments and node types are rejected.
static void test_invalid_insert(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row row = {100, "Adam", "adam@gmail.com"};

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  // NULL pointer validation.
  assert(leaf_node_insert(NULL, &row) == LEAF_INSERT_INVALID);
  assert(leaf_node_insert(node, NULL) == LEAF_INSERT_INVALID);
  assert(leaf_node_insert(NULL, NULL) == LEAF_INSERT_INVALID);

  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  // Invalid node type.
  set_node_type(node, NODE_INTERNAL);

  memcpy(snapshot, node, PAGE_SIZE);

  assert(leaf_node_insert(node, &row) == LEAF_INSERT_INVALID);
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);
}

// Verify rejection of a corrupted leaf cell count.
static void test_invalid_cell_count(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  set_leaf_node_num_cells(node, LEAF_NODE_MAX_CELLS + 1);

  Row row = {100, "Adam", "adam@gmail.com"};

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  assert(leaf_node_insert(node, &row) == LEAF_INSERT_INVALID);
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);
}

// -----------------------------------------------------------------------------
// Search tests
// -----------------------------------------------------------------------------

// Verify binary lower-bound search and exact key lookup.
static void test_binary_search(void) {
  unsigned char node[PAGE_SIZE] = {0};
  populate_search_node(node);

  const SearchTestCase cases[] = {
      {0, 0, INVALID_CELL_NUM},   {100, 0, 0},
      {200, 1, INVALID_CELL_NUM}, {300, 1, 1},
      {400, 2, INVALID_CELL_NUM}, {500, 2, 2},
      {600, 3, INVALID_CELL_NUM}, {700, 3, 3},
      {800, 4, INVALID_CELL_NUM}, {UINT32_MAX, 4, INVALID_CELL_NUM}};

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  size_t num_cases = sizeof(cases) / sizeof(cases[0]);

  for (size_t i = 0; i < num_cases; i++) {
    assert(leaf_node_find(node, cases[i].key) == cases[i].expected_lower_bound);

    assert(leaf_node_find_exact(node, cases[i].key) == cases[i].expected_exact);
  }

  // Search operations must not modify the node.
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);
}

// Verify search behavior on an empty leaf node.
static void test_empty_leaf_search(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  uint32_t keys[] = {0, 100, UINT32_MAX};

  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
    assert(leaf_node_find(node, keys[i]) == 0);

    assert(leaf_node_find_exact(node, keys[i]) == INVALID_CELL_NUM);
  }
}

// Verify search behavior on a full leaf node.
static void test_full_leaf_search(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  // Insert even keys: 2, 4, 6, ...
  for (uint32_t i = 1; i <= LEAF_NODE_MAX_CELLS; i++) {
    Row row = {i * 2, "User", "user@gmail.com"};

    assert(leaf_node_insert(node, &row) == LEAF_INSERT_SUCCESS);
  }

  assert(leaf_node_num_cells(node) == LEAF_NODE_MAX_CELLS);

  for (uint32_t i = 0; i < LEAF_NODE_MAX_CELLS; i++) {
    uint32_t key = (i + 1) * 2;

    // Existing key.
    assert(leaf_node_find(node, key) == i);
    assert(leaf_node_find_exact(node, key) == i);

    // Missing key immediately before an existing key.
    assert(leaf_node_find(node, key - 1) == i);

    assert(leaf_node_find_exact(node, key - 1) == INVALID_CELL_NUM);
  }

  // Search beyond the largest key.
  assert(leaf_node_find(node, UINT32_MAX) == LEAF_NODE_MAX_CELLS);

  assert(leaf_node_find_exact(node, UINT32_MAX) == INVALID_CELL_NUM);
}

// Verify lookup of minimum and maximum uint32_t keys.
static void test_search_boundary_keys(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row minimum = {0, "Min", "min@gmail.com"};
  Row maximum = {UINT32_MAX, "Max", "max@gmail.com"};

  assert(leaf_node_insert(node, &maximum) == LEAF_INSERT_SUCCESS);
  assert(leaf_node_insert(node, &minimum) == LEAF_INSERT_SUCCESS);

  assert(leaf_node_find(node, 0) == 0);
  assert(leaf_node_find_exact(node, 0) == 0);

  assert(leaf_node_find(node, UINT32_MAX) == 1);
  assert(leaf_node_find_exact(node, UINT32_MAX) == 1);

  assert(leaf_node_find(node, 100) == 1);
  assert(leaf_node_find_exact(node, 100) == INVALID_CELL_NUM);
}

// Verify exact lookup rejects invalid nodes.
static void test_invalid_search(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  // NULL node.
  assert(leaf_node_find_exact(NULL, 100) == INVALID_CELL_NUM);

  // Invalid node type.
  set_node_type(node, NODE_INTERNAL);

  assert(leaf_node_find_exact(node, 100) == INVALID_CELL_NUM);

  // Corrupted cell count.
  initialize_leaf_node(node);
  set_leaf_node_num_cells(node, LEAF_NODE_MAX_CELLS + 1);

  assert(leaf_node_find_exact(node, 100) == INVALID_CELL_NUM);
}

// -----------------------------------------------------------------------------
// Deletion tests
// -----------------------------------------------------------------------------

// Verify deletion of the first cell.
static void test_delete_first(void) {
  // Arrange.
  unsigned char node[PAGE_SIZE] = {0};
  populate_delete_node(node, 3);

  // Act and assert success.
  assert(leaf_node_delete(node, 100));

  // Assert remaining records.
  const uint32_t expected[] = {200, 300};

  assert_delete_keys(node, expected, 2);
}

// Verify deletion of a middle cell.
static void test_delete_middle(void) {
  // Arrange.
  unsigned char node[PAGE_SIZE] = {0};
  populate_delete_node(node, 5);

  // Act and assert success.
  assert(leaf_node_delete(node, 300));

  // Assert remaining records.
  const uint32_t expected[] = {100, 200, 400, 500};

  assert_delete_keys(node, expected, 4);
}

// Verify deletion of the last cell.
static void test_delete_last(void) {
  // Arrange.
  unsigned char node[PAGE_SIZE] = {0};
  populate_delete_node(node, 3);

  // Act and assert success.
  assert(leaf_node_delete(node, 300));

  // Assert remaining records.
  const uint32_t expected[] = {100, 200};

  assert_delete_keys(node, expected, 2);
}

// Verify deletion of the only remaining cell.
static void test_delete_only_cell(void) {
  // Arrange.
  unsigned char node[PAGE_SIZE] = {0};
  populate_delete_node(node, 1);

  // Act and assert success.
  assert(leaf_node_delete(node, 100));
  // Assert the leaf is empty.
  assert_delete_keys(node, NULL, 0);
}

// Verify that deleting a missing key leaves the node unchanged.
static void test_delete_missing_key(void) {
  unsigned char node[PAGE_SIZE] = {0};
  populate_delete_node(node, 3);

  unsigned char before[PAGE_SIZE];
  memcpy(before, node, PAGE_SIZE);

  assert(!leaf_node_delete(node, 250));
  assert(!leaf_node_delete(node, 400));

  assert(memcmp(before, node, PAGE_SIZE) == 0);
}

// Verify deletion from an empty leaf.
static void test_delete_empty_leaf(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  assert(!leaf_node_delete(node, 100));
  assert(leaf_node_num_cells(node) == 0);
}

// Verify that deletion is allowed when a leaf is full.
static void test_delete_full_leaf(void) {
  unsigned char node[PAGE_SIZE] = {0};

  populate_delete_node(node, LEAF_NODE_MAX_CELLS);

  assert(leaf_node_delete(node, 100));

  uint32_t expected[LEAF_NODE_MAX_CELLS - 1];

  for (uint32_t i = 0; i < LEAF_NODE_MAX_CELLS - 1; i++) {
    expected[i] = (i + 2) * 100;
  }

  assert_delete_keys(node, expected, LEAF_NODE_MAX_CELLS - 1);
}

// Verify rejection of invalid nodes.
static void test_delete_invalid_node(void) {
  assert(!leaf_node_delete(NULL, 100));

  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  set_node_type(node, NODE_INTERNAL);
  assert(!leaf_node_delete(node, 100));

  set_node_type(node, NODE_LEAF);
  set_leaf_node_num_cells(node, LEAF_NODE_MAX_CELLS + 1);

  assert(!leaf_node_delete(node, 100));
}

// Verify repeated deletion until the leaf becomes empty.
static void test_delete_all(void) {
  unsigned char node[PAGE_SIZE] = {0};
  populate_delete_node(node, LEAF_NODE_MAX_CELLS);

  for (uint32_t i = 0; i < LEAF_NODE_MAX_CELLS; i++) {
    uint32_t key = (i + 1) * 100;

    assert(leaf_node_delete(node, key));
    assert(leaf_node_find_exact(node, key) == INVALID_CELL_NUM);

    assert(leaf_node_num_cells(node) == LEAF_NODE_MAX_CELLS - i - 1);
  }

  assert(leaf_node_num_cells(node) == 0);
}

// -----------------------------------------------------------------------------
// Next-leaf tests
// -----------------------------------------------------------------------------

// Verify the default sibling pointer of a newly initialized leaf.
static void test_leaf_next_leaf_initialization(void) {
  unsigned char node[PAGE_SIZE] = {0};

  initialize_leaf_node(node);

  assert(leaf_node_next_leaf(node) == INVALID_PAGE_NUM);
}

// Verify reading, writing, and overwriting the sibling pointer.
static void test_leaf_next_leaf_accessors(void) {
  unsigned char node[PAGE_SIZE] = {0};

  initialize_leaf_node(node);

  set_leaf_node_next_leaf(node, 5);
  assert(leaf_node_next_leaf(node) == 5);

  set_leaf_node_next_leaf(node, 10);
  assert(leaf_node_next_leaf(node) == 10);

  set_leaf_node_next_leaf(node, 0);
  assert(leaf_node_next_leaf(node) == 0);

  set_leaf_node_next_leaf(node, INVALID_PAGE_NUM);
  assert(leaf_node_next_leaf(node) == INVALID_PAGE_NUM);
}

// Verify that modifying the sibling pointer preserves other header fields.
static void test_leaf_next_leaf_header_integrity(void) {
  unsigned char node[PAGE_SIZE] = {0};

  initialize_leaf_node(node);

  set_node_type(node, NODE_LEAF);
  set_node_root(node, false);
  set_node_parent(node, 2);
  set_leaf_node_num_cells(node, 3);

  // Modify the sibling pointer.
  set_leaf_node_next_leaf(node, 5);

  // Verify that all header fields remain correct.
  assert(get_node_type(node) == NODE_LEAF);
  assert(is_node_root(node) == false);
  assert(get_node_parent(node) == 2);
  assert(leaf_node_num_cells(node) == 3);
  assert(leaf_node_next_leaf(node) == 5);
}

// -----------------------------------------------------------------------------
// Leaf splitting tests
// -----------------------------------------------------------------------------

// Create an in-memory table containing a full root leaf.
// The caller must release the table with free_table().
static Table* create_full_leaf_table(void) {
  Pager* pager = new_pager();
  assert(pager != NULL);

  Table* table = new_table(pager);
  assert(table != NULL);

  void* node = get_page(pager, 0);
  assert(node != NULL);

  initialize_leaf_node(node);
  set_node_root(node, true);
  table->root_page_num = 0;

  // Use spaced keys so new records can be inserted between them.
  for (uint32_t i = 0; i < LEAF_NODE_MAX_CELLS; i++) {
    Row row = make_test_row((i + 1) * 10);
    assert(leaf_node_insert(node, &row) == LEAF_INSERT_SUCCESS);
  }

  table->num_rows = LEAF_NODE_MAX_CELLS;
  assert(pager->num_pages == 1);

  return table;
}

// Verify a leaf's cell count, keys, and serialized records.
static void assert_leaf_records(void* node, const uint32_t* expected_keys,
                                uint32_t count) {
  assert(node != NULL);
  assert(get_node_type(node) == NODE_LEAF);
  assert(leaf_node_num_cells(node) == count);

  for (uint32_t i = 0; i < count; i++) {
    Row expected = make_test_row(expected_keys[i]);
    assert_cell(node, i, &expected);
  }
}

// Verify the cell counts, parent pointers, and sibling links after a split.
static void assert_split_headers(Table* table, uint32_t old_page_num,
                                 uint32_t new_page_num,
                                 uint32_t original_next_leaf,
                                 uint32_t original_parent,
                                 bool original_is_root) {
  Pager* pager = table->pager;

  // Both pages must already exist before they are retrieved.
  assert(old_page_num < pager->num_pages);
  assert(new_page_num < pager->num_pages);

  void* old_node = get_page(pager, old_page_num);
  void* new_node = get_page(pager, new_page_num);

  assert(old_node != NULL);
  assert(new_node != NULL);
  assert(old_node != new_node);

  assert(get_node_type(old_node) == NODE_LEAF);
  assert(get_node_type(new_node) == NODE_LEAF);

  assert(leaf_node_num_cells(old_node) == LEAF_NODE_LEFT_SPLIT_COUNT);
  assert(leaf_node_num_cells(new_node) == LEAF_NODE_RIGHT_SPLIT_COUNT);

  assert(leaf_node_next_leaf(old_node) == new_page_num);
  assert(leaf_node_next_leaf(new_node) == original_next_leaf);

  assert(get_node_parent(old_node) == original_parent);
  assert(get_node_parent(new_node) == original_parent);

  assert(is_node_root(old_node) == original_is_root);
  assert(!is_node_root(new_node));
}

// Verify splitting when inserting the smallest key.
static void test_leaf_split_first(void) {
  Table* table = create_full_leaf_table();
  Row row = make_test_row(5);

  assert(leaf_node_split_and_insert(table, 0, 0, &row));
  assert(table->pager->num_pages == 2);
  assert_split_headers(table, 0, 1, INVALID_PAGE_NUM, INVALID_PAGE_NUM, true);

  const uint32_t left_keys[] = {5, 10, 20, 30, 40, 50, 60};
  const uint32_t right_keys[] = {70, 80, 90, 100, 110, 120, 130};

  assert_leaf_records(get_page(table->pager, 0), left_keys,
                      sizeof(left_keys) / sizeof(left_keys[0]));
  assert_leaf_records(get_page(table->pager, 1), right_keys,
                      sizeof(right_keys) / sizeof(right_keys[0]));

  // The statement layer owns the table row count.
  assert(table->num_rows == LEAF_NODE_MAX_CELLS);
  free_table(table);
}

// Verify splitting when inserting at the boundary between the two leaves.
static void test_leaf_split_middle(void) {
  Table* table = create_full_leaf_table();
  Row row = make_test_row(75);

  assert(leaf_node_split_and_insert(table, 0, 7, &row));
  assert(table->pager->num_pages == 2);
  assert_split_headers(table, 0, 1, INVALID_PAGE_NUM, INVALID_PAGE_NUM, true);

  const uint32_t left_keys[] = {10, 20, 30, 40, 50, 60, 70};
  const uint32_t right_keys[] = {75, 80, 90, 100, 110, 120, 130};

  assert_leaf_records(get_page(table->pager, 0), left_keys,
                      sizeof(left_keys) / sizeof(left_keys[0]));
  assert_leaf_records(get_page(table->pager, 1), right_keys,
                      sizeof(right_keys) / sizeof(right_keys[0]));

  assert(table->num_rows == LEAF_NODE_MAX_CELLS);
  free_table(table);
}

// Verify splitting when inserting the largest key.
static void test_leaf_split_last(void) {
  Table* table = create_full_leaf_table();
  Row row = make_test_row(140);

  assert(leaf_node_split_and_insert(table, 0, LEAF_NODE_MAX_CELLS, &row));
  assert(table->pager->num_pages == 2);
  assert_split_headers(table, 0, 1, INVALID_PAGE_NUM, INVALID_PAGE_NUM, true);

  const uint32_t left_keys[] = {10, 20, 30, 40, 50, 60, 70};
  const uint32_t right_keys[] = {80, 90, 100, 110, 120, 130, 140};

  assert_leaf_records(get_page(table->pager, 0), left_keys,
                      sizeof(left_keys) / sizeof(left_keys[0]));
  assert_leaf_records(get_page(table->pager, 1), right_keys,
                      sizeof(right_keys) / sizeof(right_keys[0]));

  assert(table->num_rows == LEAF_NODE_MAX_CELLS);
  free_table(table);
}

// Verify that a split preserves the old leaf's original next sibling.
static void test_leaf_split_sibling(void) {
  Table* table = create_full_leaf_table();
  Pager* pager = table->pager;
  void* old_node = get_page(pager, 0);

  void* sibling = get_page(pager, 1);
  assert(sibling != NULL);
  initialize_leaf_node(sibling);

  Row sibling_row = make_test_row(200);
  assert(leaf_node_insert(sibling, &sibling_row) == LEAF_INSERT_SUCCESS);

  set_leaf_node_next_leaf(old_node, 1);
  table->num_rows++;

  unsigned char sibling_before[PAGE_SIZE];
  memcpy(sibling_before, sibling, PAGE_SIZE);

  Row row = make_test_row(75);

  assert(leaf_node_split_and_insert(table, 0, 7, &row));
  assert(pager->num_pages == 3);
  assert_split_headers(table, 0, 2, 1, INVALID_PAGE_NUM, true);

  // The chain must be 0 -> 2 -> 1. Page 1 must remain unchanged.
  assert(memcmp(sibling_before, sibling, PAGE_SIZE) == 0);
  assert_cell(sibling, 0, &sibling_row);
  assert(table->num_rows == LEAF_NODE_MAX_CELLS + 1);

  free_table(table);
}

// Verify that the right leaf inherits the existing leaf's parent.
static void test_leaf_split_parent(void) {
  Table* table = create_full_leaf_table();
  Pager* pager = table->pager;
  void* old_node = get_page(pager, 0);

  // Use a placeholder internal root. Child references are tested later.
  void* parent = get_page(pager, 1);
  assert(parent != NULL);
  set_node_type(parent, NODE_INTERNAL);
  set_node_root(parent, true);
  set_node_parent(parent, INVALID_PAGE_NUM);

  table->root_page_num = 1;
  set_node_root(old_node, false);
  set_node_parent(old_node, 1);

  unsigned char parent_before[PAGE_SIZE];
  memcpy(parent_before, parent, PAGE_SIZE);

  Row row = make_test_row(75);

  assert(leaf_node_split_and_insert(table, 0, 7, &row));
  assert(pager->num_pages == 3);
  assert_split_headers(table, 0, 2, INVALID_PAGE_NUM, 1, false);

  // Parent child references are not modified at this stage.
  assert(memcmp(parent_before, parent, PAGE_SIZE) == 0);
  assert(table->root_page_num == 1);
  assert(table->num_rows == LEAF_NODE_MAX_CELLS);

  free_table(table);
}

// Verify invalid requests fail before allocating or changing leaf pages.
static void test_leaf_split_invalid(void) {
  Table* table = create_full_leaf_table();
  Pager* pager = table->pager;
  void* old_node = get_page(pager, 0);
  Row row = make_test_row(75);

  unsigned char before[PAGE_SIZE];
  memcpy(before, old_node, PAGE_SIZE);
  uint32_t original_num_pages = pager->num_pages;

  // Invalid table and input row.
  assert(!leaf_node_split_and_insert(NULL, 0, 7, &row));
  Table invalid_table = {0};
  assert(!leaf_node_split_and_insert(&invalid_table, 0, 7, &row));
  assert(!leaf_node_split_and_insert(table, 0, 7, NULL));

  // Nonexistent page and out-of-range cell index.
  assert(!leaf_node_split_and_insert(table, original_num_pages, 7, &row));
  assert(!leaf_node_split_and_insert(
      table, 0, LEAF_NODE_MAX_CELLS + 1, &row));

  assert(pager->num_pages == original_num_pages);
  assert(memcmp(before, old_node, PAGE_SIZE) == 0);

  // Reject an internal node and preserve its existing bytes.
  set_node_type(old_node, NODE_INTERNAL);
  memcpy(before, old_node, PAGE_SIZE);

  assert(!leaf_node_split_and_insert(table, 0, 7, &row));
  assert(pager->num_pages == original_num_pages);
  assert(memcmp(before, old_node, PAGE_SIZE) == 0);

  // Reject a leaf that is not full.
  set_node_type(old_node, NODE_LEAF);
  set_leaf_node_num_cells(old_node, LEAF_NODE_MAX_CELLS - 1);
  memcpy(before, old_node, PAGE_SIZE);

  assert(!leaf_node_split_and_insert(table, 0, 7, &row));
  assert(pager->num_pages == original_num_pages);
  assert(memcmp(before, old_node, PAGE_SIZE) == 0);

  assert(table->num_rows == LEAF_NODE_MAX_CELLS);
  free_table(table);
}

// Verify that splitting fails without modifying the leaf when the pager is full.
static void test_leaf_split_full_pager(void) {
  Table* table = create_full_leaf_table();
  Pager* pager = table->pager;
  void* old_node = get_page(pager, 0);

  // Fill the remaining slots in the pager's page cache.
  for (uint32_t i = 1; i < TABLE_MAX_PAGES; i++) {
    assert(get_page(pager, i) != NULL);
  }
  assert(pager->num_pages == TABLE_MAX_PAGES);

  unsigned char before[PAGE_SIZE];
  memcpy(before, old_node, PAGE_SIZE);
  Row row = make_test_row(75);

  assert(!leaf_node_split_and_insert(table, 0, 7, &row));
  assert(pager->num_pages == TABLE_MAX_PAGES);
  assert(memcmp(before, old_node, PAGE_SIZE) == 0);
  assert(table->num_rows == LEAF_NODE_MAX_CELLS);

  free_table(table);
}

// Run a test group and return the number of tests completed.
static size_t run_tests(const char* group, const TestCase* tests,
                        size_t count) {
  printf("\n%s tests\n", group);
  for (size_t i = 0; i < count; i++) {
    printf("[ RUN  ] %s\n", tests[i].name);
    fflush(stdout);
    tests[i].run();
    printf("[ PASS ] %s\n", tests[i].name);
  }
  return count;
}

// Run all leaf tests. Return zero if every assertion succeeds.
int main(void) {
  size_t passed = 0;

  const TestCase insertion_tests[] = {
      {"empty_leaf_insert", test_empty_leaf_insert},
      {"sorted_insert", test_sorted_insert},
      {"duplicate_key", test_duplicate_key},
      {"full_leaf", test_full_leaf},
      {"append_after_delete", test_append_after_delete},
      {"insert_at_position", test_insert_at_position},
      {"boundary_keys", test_boundary_keys},
      {"invalid_insert", test_invalid_insert},
      {"invalid_cell_count", test_invalid_cell_count},
  };
  passed += run_tests("Insertion", insertion_tests,
                      sizeof(insertion_tests) / sizeof(insertion_tests[0]));

  const TestCase search_tests[] = {
      {"binary_search", test_binary_search},
      {"empty_leaf_search", test_empty_leaf_search},
      {"full_leaf_search", test_full_leaf_search},
      {"search_boundary_keys", test_search_boundary_keys},
      {"invalid_search", test_invalid_search},
  };
  passed += run_tests("Search", search_tests,
                      sizeof(search_tests) / sizeof(search_tests[0]));

  const TestCase deletion_tests[] = {
      {"delete_first", test_delete_first},
      {"delete_middle", test_delete_middle},
      {"delete_last", test_delete_last},
      {"delete_only_cell", test_delete_only_cell},
      {"delete_missing_key", test_delete_missing_key},
      {"delete_empty_leaf", test_delete_empty_leaf},
      {"delete_full_leaf", test_delete_full_leaf},
      {"delete_invalid_node", test_delete_invalid_node},
      {"delete_all", test_delete_all},
  };
  passed += run_tests("Deletion", deletion_tests,
                      sizeof(deletion_tests) / sizeof(deletion_tests[0]));

  const TestCase sibling_tests[] = {
      {"leaf_next_leaf_initialization", test_leaf_next_leaf_initialization},
      {"leaf_next_leaf_accessors", test_leaf_next_leaf_accessors},
      {"leaf_next_leaf_header_integrity", test_leaf_next_leaf_header_integrity},
  };
  passed += run_tests("Leaf Sibling", sibling_tests,
                      sizeof(sibling_tests) / sizeof(sibling_tests[0]));

  const TestCase split_tests[] = {
      {"leaf_split_first", test_leaf_split_first},
      {"leaf_split_middle", test_leaf_split_middle},
      {"leaf_split_last", test_leaf_split_last},
      {"leaf_split_sibling", test_leaf_split_sibling},
      {"leaf_split_parent", test_leaf_split_parent},
      {"leaf_split_invalid", test_leaf_split_invalid},
      {"leaf_split_full_pager", test_leaf_split_full_pager},
  };
  passed += run_tests("Leaf Splitting", split_tests,
                      sizeof(split_tests) / sizeof(split_tests[0]));

  printf("\nAll %zu tests passed.\n", passed);
  return 0;
}
