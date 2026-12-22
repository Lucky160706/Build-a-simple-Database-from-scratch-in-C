#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "btree.h"
#include "row.h"

// Verify the key and serialized Row at a specified cell.
static void assert_cell(void* node, uint32_t cell_num, const Row* expected) {
  assert(leaf_node_key(node, cell_num) == expected->id);

  Row actual;
  deserialize_row(leaf_node_value(node, cell_num), &actual);

  assert(actual.id == expected->id);
  assert(strcmp(actual.username, expected->username) == 0);
  assert(strcmp(actual.email, expected->email) == 0);
}

// Verify insertion into an empty leaf node.
static void test_empty_leaf_insert(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row row = {100, "Adam", "adam@gmail.com"};

  assert(leaf_node_num_cells(node) == 0);
  assert(leaf_node_insert(node, &row));
  assert(leaf_node_num_cells(node) == 1);

  assert_cell(node, 0, &row);

  printf("[PASS] Empty leaf insertion\n");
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
    assert(leaf_node_insert(node, &rows[i]));
    assert(leaf_node_num_cells(node) == i + 1);

    // Verify sorted order after every insertion.
    for (uint32_t j = 1; j <= i; j++) {
      assert(leaf_node_key(node, j - 1) < leaf_node_key(node, j));
    }
  }

  uint32_t expected_indices[] = {1, 3, 0, 4, 2};

  // Verify that keys and Rows remain correctly associated.
  for (uint32_t i = 0; i < 5; i++) {
    assert_cell(node, i, &rows[expected_indices[i]]);
  }

  printf("[PASS] Sorted insertion\n");
}

// Verify that duplicate keys are rejected without modifying the node.
static void test_duplicate_key(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row original = {100, "Adam", "adam@gmail.com"};
  Row duplicate = {100, "Bob", "bob@gmail.com"};

  assert(leaf_node_insert(node, &original));

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  assert(!leaf_node_insert(node, &duplicate));
  assert(leaf_node_num_cells(node) == 1);

  // Verify that no bytes were modified.
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  assert_cell(node, 0, &original);

  printf("[PASS] Duplicate key rejection\n");
}

// Verify that insertion into a full leaf is rejected.
static void test_full_leaf(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  // Insert in descending order to exercise cell shifting.
  for (uint32_t i = LEAF_NODE_MAX_CELLS; i > 0; i--) {
    Row row = {i, "User", "user@gmail.com"};

    assert(leaf_node_insert(node, &row));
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

  assert(!leaf_node_insert(node, &extra));
  assert(leaf_node_num_cells(node) == LEAF_NODE_MAX_CELLS);
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  printf("[PASS] Full leaf rejection\n");
}

// Verify insertion of minimum and maximum uint32_t keys.
static void test_boundary_keys(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row maximum = {UINT32_MAX, "Max", "max@gmail.com"};
  Row minimum = {0, "Min", "min@gmail.com"};

  assert(leaf_node_insert(node, &maximum));
  assert(leaf_node_insert(node, &minimum));

  assert(leaf_node_num_cells(node) == 2);

  assert_cell(node, 0, &minimum);
  assert_cell(node, 1, &maximum);

  printf("[PASS] Boundary keys\n");
}

// Verify that invalid arguments and node types are rejected.
static void test_invalid_insert(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row row = {100, "Adam", "adam@gmail.com"};

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  // NULL pointer validation.
  assert(!leaf_node_insert(NULL, &row));
  assert(!leaf_node_insert(node, NULL));
  assert(!leaf_node_insert(NULL, NULL));

  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  // Invalid node type.
  set_node_type(node, NODE_INTERNAL);

  memcpy(snapshot, node, PAGE_SIZE);

  assert(!leaf_node_insert(node, &row));
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  printf("[PASS] Invalid insertion\n");
}

// Verify rejection of a corrupted leaf cell count.
static void test_invalid_cell_count(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  set_leaf_node_num_cells(node, LEAF_NODE_MAX_CELLS + 1);

  Row row = {100, "Adam", "adam@gmail.com"};

  unsigned char snapshot[PAGE_SIZE];
  memcpy(snapshot, node, PAGE_SIZE);

  assert(!leaf_node_insert(node, &row));
  assert(memcmp(snapshot, node, PAGE_SIZE) == 0);

  printf("[PASS] Invalid cell count rejection\n");
}

typedef struct {
  uint32_t key;
  uint32_t expected_lower_bound;
  uint32_t expected_exact;
} SearchTestCase;

// Initialize a leaf node with four sorted records.
static void populate_search_node(void* node) {
  initialize_leaf_node(node);

  Row rows[] = {{100, "Adam", "adam@gmail.com"},
                {300, "Bob", "bob@gmail.com"},
                {500, "Charlie", "charlie@gmail.com"},
                {700, "David", "david@gmail.com"}};

  for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
    assert(leaf_node_insert(node, &rows[i]));
  }
}

// Verify binary lower-bound search and exact key lookup.
static void test_binary_search(void) {
  unsigned char node[PAGE_SIZE] = {0};
  populate_search_node(node);

  SearchTestCase cases[] = {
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

  printf("[PASS] Binary lower-bound search\n");
  printf("[PASS] Exact key lookup\n");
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

  printf("[PASS] Empty leaf search\n");
}

// Verify search behavior on a full leaf node.
static void test_full_leaf_search(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  // Insert even keys: 2, 4, 6, ...
  for (uint32_t i = 1; i <= LEAF_NODE_MAX_CELLS; i++) {
    Row row = {i * 2, "User", "user@gmail.com"};

    assert(leaf_node_insert(node, &row));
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

  printf("[PASS] Full leaf search\n");
}

// Verify lookup of minimum and maximum uint32_t keys.
static void test_search_boundary_keys(void) {
  unsigned char node[PAGE_SIZE] = {0};
  initialize_leaf_node(node);

  Row minimum = {0, "Min", "min@gmail.com"};
  Row maximum = {UINT32_MAX, "Max", "max@gmail.com"};

  assert(leaf_node_insert(node, &maximum));
  assert(leaf_node_insert(node, &minimum));

  assert(leaf_node_find(node, 0) == 0);
  assert(leaf_node_find_exact(node, 0) == 0);

  assert(leaf_node_find(node, UINT32_MAX) == 1);
  assert(leaf_node_find_exact(node, UINT32_MAX) == 1);

  assert(leaf_node_find(node, 100) == 1);
  assert(leaf_node_find_exact(node, 100) == INVALID_CELL_NUM);

  printf("[PASS] Boundary key search\n");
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

  printf("[PASS] Invalid node search\n");
}

// Run all B-tree insertion and search tests.
int main(void) {
  printf("Running B-tree insertion tests...\n\n");

  test_empty_leaf_insert();
  test_sorted_insert();
  test_duplicate_key();
  test_full_leaf();
  test_boundary_keys();
  test_invalid_insert();
  test_invalid_cell_count();

  printf("\nRunning B-tree search tests...\n\n");

  test_binary_search();
  test_empty_leaf_search();
  test_full_leaf_search();
  test_search_boundary_keys();
  test_invalid_search();

  printf("\nAll B-tree tests passed!\n");

  return 0;
}