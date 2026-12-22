#include "cursor.h"

#include <stdlib.h>

#include "btree.h"

// Check whether the Cursor has a valid Table and Pager.
static bool is_valid_cursor(const Cursor* cursor);

// Retrieve and validate an existing leaf node.
// Return NULL if the page or leaf node is invalid.
static void* get_valid_leaf_node(Table* table, uint32_t page_num);

// Allocate and initialize a Cursor at the specified position.
// Return NULL on allocation failure.
static Cursor* new_cursor(Table* table, uint32_t page_num, uint32_t cell_num,
                          bool end_of_table);

Cursor* table_start(Table* table) {
  const void* root_node = get_valid_root_leaf(table);

  if (root_node == NULL) {
    return NULL;
  }

  return new_cursor(table, table->root_page_num, 0,
                    leaf_node_num_cells(root_node) == 0);
}

Cursor* table_end(Table* table) {
  const void* root_node = get_valid_root_leaf(table);

  if (root_node == NULL) {
    return NULL;
  }

  return new_cursor(table, table->root_page_num, leaf_node_num_cells(root_node),
                    true);
}

Cursor* table_find(Table* table, uint32_t key) {
  void* root_node = get_valid_root_leaf(table);

  if (root_node == NULL) {
    return NULL;
  }

  uint32_t cell_num = leaf_node_find(root_node, key);

  uint32_t num_cells = leaf_node_num_cells(root_node);

  return new_cursor(table, table->root_page_num, cell_num,
                    cell_num == num_cells);
}

Cursor* table_find_exact(Table* table, uint32_t key) {
  Cursor* cursor = table_find(table, key);

  if (cursor == NULL) {
    return NULL;
  }

  if (cursor->end_of_table) {
    free_cursor(cursor);
    return NULL;
  }

  const void* node = get_valid_leaf_node(table, cursor->page_num);

  if (node == NULL) {
    free_cursor(cursor);
    return NULL;
  }

  uint32_t current_key = leaf_node_key(node, cursor->cell_num);

  if (current_key != key) {
    free_cursor(cursor);
    return NULL;
  }

  return cursor;
}

void* cursor_value(Cursor* cursor) {
  // Check if cursor and table exist
  if (!is_valid_cursor(cursor)) {
    return NULL;
  }

  // EOF - No record at EOF
  if (cursor->end_of_table) {
    return NULL;
  }

  void* node = get_valid_leaf_node(cursor->table, cursor->page_num);

  if (node == NULL) {
    return NULL;
  }

  uint32_t num_cells = leaf_node_num_cells(node);

  if (cursor->cell_num == num_cells) {
    return NULL;
  }

  return leaf_node_value(node, cursor->cell_num);
}

bool cursor_advance(Cursor* cursor) {
  if (!is_valid_cursor(cursor)) {
    return false;
  }

  if (cursor->end_of_table) {
    return true;
  }

  const void* node = get_valid_leaf_node(cursor->table, cursor->page_num);

  if (node == NULL) {
    return false;
  }

  uint32_t num_cells = leaf_node_num_cells(node);

  if (cursor->cell_num >= num_cells) {
    return false;
  }

  cursor->cell_num++;

  cursor->end_of_table = cursor->cell_num == num_cells;

  return true;
}

bool cursor_seek(Cursor* cursor, uint32_t page_num, uint32_t cell_num) {
  if (!is_valid_cursor(cursor)) {
    return false;
  }

  if (page_num != cursor->table->root_page_num) {
    return false;
  }

  const void* node = get_valid_leaf_node(cursor->table, page_num);

  if (node == NULL) {
    return false;
  }

  uint32_t num_cells = leaf_node_num_cells(node);

  if (cell_num > num_cells) {
    return false;
  }

  cursor->page_num = page_num;
  cursor->cell_num = cell_num;
  cursor->end_of_table = (cell_num == num_cells);

  return true;
}

void free_cursor(Cursor* cursor) { free(cursor); }

static bool is_valid_cursor(const Cursor* cursor) {
  return cursor != NULL && is_valid_table(cursor->table);
}

static void* get_valid_leaf_node(Table* table, uint32_t page_num) {
  if (!is_valid_table(table)) {
    return NULL;
  }

  // Ensure the requested logical page exists.
  if (page_num >= table->pager->num_pages) {
    return NULL;
  }

  void* node = get_page(table->pager, page_num);

  if (node == NULL) {
    return NULL;
  }

  if (get_node_type(node) != NODE_LEAF) {
    return NULL;
  }

  uint32_t num_cells = leaf_node_num_cells(node);

  if (num_cells > LEAF_NODE_MAX_CELLS) {
    return NULL;
  }

  return node;
}

static Cursor* new_cursor(Table* table, uint32_t page_num, uint32_t cell_num,
                          bool end_of_table) {
  Cursor* cursor = (Cursor*)malloc(sizeof(Cursor));

  if (cursor == NULL) {
    return NULL;
  }

  cursor->table = table;
  cursor->page_num = page_num;
  cursor->cell_num = cell_num;
  cursor->end_of_table = end_of_table;

  return cursor;
}