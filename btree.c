#include "btree.h"

#include <stdio.h>
#include <string.h>

#include "row.h"

// Shift occupied cells one position to the right,
// starting at the specified insertion position.
static void leaf_node_shift_right(void* node, uint32_t cell_num);

// Shift all cells after cell_num one position to the left.
static void leaf_node_shift_left(void* node, uint32_t cell_num);

// Validate the node and row before insertion.
static LeafInsertResult validate_leaf_insert_input(const void* node,
                                                   const Row* row);

// Validate insertion position and key ordering.
static LeafInsertResult is_valid_insert_position(const void* node,
                                                 uint32_t cell_num,
                                                 uint32_t key);

// Perform insertion without repeated validation.
static void leaf_node_insert_unchecked(void* node, uint32_t cell_num,
                                       const Row* row);

// Distribute the records of a full leaf and a new row between
// two leaf nodes while preserving sorted key order.
// Assume old_node is full and new_node is initialized and empty.
static void leaf_node_redistribute(void* old_node, void* new_node,
                                   uint32_t cell_num, const Row* row);

NodeType get_node_type(const void* node) {
  uint8_t type;

  // Pointer arithmetic gives the field's address, not its value.
  // Use memcpy() to read the value safely and avoid unaligned access.
  memcpy(&type, (const unsigned char*)node + NODE_TYPE_OFFSET, NODE_TYPE_SIZE);

  return (NodeType)type;
}

void set_node_type(void* node, NodeType type) {
  uint8_t raw_type = (uint8_t)type;

  memcpy((unsigned char*)node + NODE_TYPE_OFFSET, &raw_type, NODE_TYPE_SIZE);
}

bool is_node_root(const void* node) {
  uint8_t is_root;
  memcpy(&is_root, (const unsigned char*)node + IS_ROOT_OFFSET, IS_ROOT_SIZE);

  return is_root;
}

void set_node_root(void* node, bool is_root) {
  memcpy((unsigned char*)node + IS_ROOT_OFFSET, &is_root, IS_ROOT_SIZE);
}

uint32_t get_node_parent(const void* node) {
  uint32_t node_parent;
  memcpy(&node_parent, (const unsigned char*)node + PARENT_POINTER_OFFSET,
         PARENT_POINTER_SIZE);
  return node_parent;
}

void set_node_parent(void* node, uint32_t parent_page_num) {
  memcpy((unsigned char*)node + PARENT_POINTER_OFFSET, &parent_page_num,
         PARENT_POINTER_SIZE);
}

uint32_t leaf_node_num_cells(const void* node) {
  uint32_t num_cells;
  memcpy(&num_cells, (const unsigned char*)node + LEAF_NODE_NUM_CELLS_OFFSET,
         LEAF_NODE_NUM_CELLS_SIZE);

  return num_cells;
}

void set_leaf_node_num_cells(void* node, uint32_t num_cells) {
  memcpy((unsigned char*)node + LEAF_NODE_NUM_CELLS_OFFSET, &num_cells,
         LEAF_NODE_NUM_CELLS_SIZE);
}

void* leaf_node_cell(void* node, uint32_t cell_num) {
  return (unsigned char*)node + LEAF_NODE_HEADER_SIZE +
         cell_num * LEAF_NODE_CELL_SIZE;
}

const void* leaf_node_cell_const(const void* node, uint32_t cell_num) {
  return (const unsigned char*)node + LEAF_NODE_HEADER_SIZE +
         cell_num * LEAF_NODE_CELL_SIZE;
}

uint32_t leaf_node_key(const void* node, uint32_t cell_num) {
  uint32_t node_key;
  memcpy(&node_key,
         (const unsigned char*)leaf_node_cell_const(node, cell_num) +
             LEAF_NODE_KEY_OFFSET,
         LEAF_NODE_KEY_SIZE);

  return node_key;
}

void set_leaf_node_key(void* node, uint32_t cell_num, uint32_t key) {
  memcpy((unsigned char*)leaf_node_cell(node, cell_num) + LEAF_NODE_KEY_OFFSET,
         &key, LEAF_NODE_KEY_SIZE);
}

void* leaf_node_value(void* node, uint32_t cell_num) {
  return (unsigned char*)leaf_node_cell(node, cell_num) +
         LEAF_NODE_VALUE_OFFSET;
}

void initialize_leaf_node(void* node) {
  set_node_type(node, NODE_LEAF);
  set_node_root(node, false);
  set_node_parent(node, INVALID_PAGE_NUM);
  set_leaf_node_num_cells(node, 0);
  set_leaf_node_next_leaf(node, INVALID_PAGE_NUM);
}

bool validate_root_leaf(const void* node) {
  if (node == NULL) {
    return false;
  }

  if (get_node_type(node) != NODE_LEAF) {
    return false;
  }

  if (is_node_root(node) && get_node_parent(node) == INVALID_PAGE_NUM &&
      leaf_node_num_cells(node) <= LEAF_NODE_MAX_CELLS) {
    return true;
  }

  return false;
}

uint32_t leaf_node_find(const void* node, uint32_t key) {
  uint32_t num_cells = leaf_node_num_cells(node);

  int left = 0;
  int right = (int)num_cells - 1;

  uint32_t ans = num_cells;

  while (left <= right) {
    int mid = left + (right - left) / 2;

    uint32_t current_key = leaf_node_key(node, (uint32_t)mid);
    if (current_key >= key) {
      ans = (uint32_t)mid;
      right = mid - 1;
    } else {
      left = mid + 1;
    }
  }
  return ans;
}

uint32_t leaf_node_find_exact(const void* node, uint32_t key) {
  if (node == NULL || get_node_type(node) != NODE_LEAF) {
    return INVALID_CELL_NUM;
  }

  uint32_t num_cells = leaf_node_num_cells(node);

  if (num_cells > LEAF_NODE_MAX_CELLS) {
    return INVALID_CELL_NUM;
  }

  uint32_t cell_num = leaf_node_find(node, key);

  if (cell_num >= num_cells || leaf_node_key(node, cell_num) != key) {
    return INVALID_CELL_NUM;
  }
  return cell_num;
}

LeafInsertResult leaf_node_insert(void* node, const Row* row) {
  LeafInsertResult result = validate_leaf_insert_input(node, row);

  if (result != LEAF_INSERT_SUCCESS) {
    return result;
  }

  uint32_t cell_num = leaf_node_find(node, row->id);

  result = is_valid_insert_position(node, cell_num, row->id);

  if (result != LEAF_INSERT_SUCCESS) {
    return result;
  }

  leaf_node_insert_unchecked(node, cell_num, row);

  return LEAF_INSERT_SUCCESS;
}

bool leaf_node_delete(void* node, uint32_t key) {
  if (node == NULL) {
    return false;
  }

  if (get_node_type(node) != NODE_LEAF) {
    return false;
  }

  uint32_t num_cells = leaf_node_num_cells(node);

  // num_cells = LEAF_NODE_MAX_CELLS is accepted because delete is allowed when
  // table is full.
  if (num_cells > LEAF_NODE_MAX_CELLS) {
    return false;
  }

  // Locate the cell containing the target key.
  uint32_t cell_num = leaf_node_find_exact(node, key);

  if (cell_num == INVALID_CELL_NUM) {
    return false;
  }

  leaf_node_shift_left(node, cell_num);

  set_leaf_node_num_cells(node, num_cells - 1);

  return true;
}

LeafInsertResult leaf_node_insert_at(void* node, uint32_t cell_num,
                                     const Row* row) {
  LeafInsertResult result = validate_leaf_insert_input(node, row);

  if (result != LEAF_INSERT_SUCCESS) {
    return result;
  }

  result = is_valid_insert_position(node, cell_num, row->id);

  if (result != LEAF_INSERT_SUCCESS) {
    return result;
  }

  leaf_node_insert_unchecked(node, cell_num, row);

  return LEAF_INSERT_SUCCESS;
}

bool leaf_node_delete_at(void* node, uint32_t cell_num) {
  if (node == NULL) {
    return false;
  }

  if (get_node_type(node) != NODE_LEAF) {
    return false;
  }

  uint32_t num_cells = leaf_node_num_cells(node);

  // num_cells = LEAF_NODE_MAX_CELLS is accepted because delete is allowed when
  // table is full.
  if (num_cells > LEAF_NODE_MAX_CELLS || cell_num >= num_cells) {
    return false;
  }

  leaf_node_shift_left(node, cell_num);

  set_leaf_node_num_cells(node, num_cells - 1);

  return true;
}

uint32_t leaf_node_next_leaf(const void* node) {
  uint32_t next_leaf;
  memcpy(&next_leaf, (const unsigned char*)node + LEAF_NODE_NEXT_LEAF_OFFSET,
         LEAF_NODE_NEXT_LEAF_SIZE);
  return next_leaf;
}

void set_leaf_node_next_leaf(void* node, uint32_t next_leaf) {
  memcpy((unsigned char*)node + LEAF_NODE_NEXT_LEAF_OFFSET, &next_leaf,
         LEAF_NODE_NEXT_LEAF_SIZE);
}

bool leaf_node_split_and_insert(Table* table, uint32_t old_page_num,
                                uint32_t cell_num, const Row* row) {
  // Validate the table and input row.
  if (!is_valid_table(table) || row == NULL) {
    return false;
  }

  Pager* pager = table->pager;

  if (old_page_num >= pager->num_pages) {
    return false;
  }

  void* old_node = get_page(pager, old_page_num);

  if (old_node == NULL) {
    return false;
  }

  // Ensure the existing node is a full leaf.
  if (get_node_type(old_node) != NODE_LEAF) {
    return false;
  }

  if (leaf_node_num_cells(old_node) != LEAF_NODE_MAX_CELLS) {
    return false;
  }

  // Check whether the pager has enough capacity for the split.
  bool splitting_root = is_node_root(old_node);

  uint32_t required_pages = splitting_root ? 2 : 1;

  uint32_t remaining_pages = TABLE_MAX_PAGES - pager->num_pages;

  if (remaining_pages < required_pages) {
    return false;
  }

  // Validate the insertion position.
  if (cell_num > LEAF_NODE_MAX_CELLS) {
    return false;
  }

  // Find an available page for the new leaf.
  uint32_t new_page_num = get_unused_page_num(pager);

  if (new_page_num == INVALID_PAGE_NUM) {
    return false;
  }

  // Allocate and initialize the new leaf.
  void* new_node = get_page(pager, new_page_num);

  if (new_node == NULL) {
    return false;
  }

  uint32_t left_child_page_num = INVALID_PAGE_NUM;

  // Allocate an additional left leaf only when splitting the root.
  if (splitting_root) {
    left_child_page_num = get_unused_page_num(pager);

    if (left_child_page_num == INVALID_PAGE_NUM) {
      // Roll back the right-page allocation.
      if (!pager_release_last_page(pager, new_page_num)) {
        fprintf(stderr, "Failed to roll back page allocation.\n");
      }
      pager_release_last_page(pager, new_page_num);
      return false;
    }

    void* left_child = get_page(pager, left_child_page_num);

    if (left_child == NULL) {
      // Roll back the right-page allocation.
      if (!pager_release_last_page(pager, new_page_num)) {
        fprintf(stderr, "Failed to roll back page allocation.\n");
      }

      return false;
    }
  }

  initialize_leaf_node(new_node);

  // Both leaves inherit the same parent.
  set_node_parent(new_node, get_node_parent(old_node));

  // Insert the new leaf into the existing sibling chain.
  uint32_t old_next_leaf = leaf_node_next_leaf(old_node);

  set_leaf_node_next_leaf(new_node, old_next_leaf);
  set_leaf_node_next_leaf(old_node, new_page_num);

  // Redistribute existing records and insert the new row.
  leaf_node_redistribute(old_node, new_node, cell_num, row);

  // Create an internal root when splittingthe root leaf.
  if (splitting_root) {
    return create_new_root(table, left_child_page_num, new_page_num);
  }

  return true;
}

uint32_t internal_node_num_keys(const void* node) {
  uint32_t num_keys;
  memcpy(&num_keys, (const unsigned char*)node + INTERNAL_NODE_NUM_KEYS_OFFSET,
         INTERNAL_NODE_NUM_KEYS_SIZE);

  return num_keys;
}

void set_internal_node_num_keys(void* node, uint32_t num_keys) {
  memcpy((unsigned char*)node + INTERNAL_NODE_NUM_KEYS_OFFSET, &num_keys,
         INTERNAL_NODE_NUM_KEYS_SIZE);
}

uint32_t internal_node_right_child(const void* node) {
  uint32_t right_child;
  memcpy(&right_child,
         (const unsigned char*)node + INTERNAL_NODE_RIGHT_CHILD_OFFSET,
         INTERNAL_NODE_RIGHT_CHILD_SIZE);

  return right_child;
}

void set_internal_node_right_child(void* node, uint32_t right_child) {
  memcpy((unsigned char*)node + INTERNAL_NODE_RIGHT_CHILD_OFFSET, &right_child,
         INTERNAL_NODE_RIGHT_CHILD_SIZE);
}

void* internal_node_cell(void* node, uint32_t cell_num) {
  return (unsigned char*)node + INTERNAL_NODE_HEADER_SIZE +
         cell_num * INTERNAL_NODE_CELL_SIZE;
}

const void* internal_node_cell_const(const void* node, uint32_t cell_num) {
  return (const unsigned char*)node + INTERNAL_NODE_HEADER_SIZE +
         cell_num * INTERNAL_NODE_CELL_SIZE;
}

uint32_t internal_node_key(const void* node, uint32_t cell_num) {
  uint32_t node_key;

  const void* cell = internal_node_cell_const(node, cell_num);

  memcpy(&node_key, (const unsigned char*)cell + INTERNAL_NODE_KEY_OFFSET,
         INTERNAL_NODE_KEY_SIZE);

  return node_key;
}

void set_internal_node_key(void* node, uint32_t cell_num, uint32_t node_key) {
  void* cell = internal_node_cell(node, cell_num);

  memcpy((unsigned char*)cell + INTERNAL_NODE_KEY_OFFSET, &node_key,
         INTERNAL_NODE_KEY_SIZE);
}

uint32_t internal_node_child(const void* node, uint32_t child_num) {
  uint32_t num_keys = internal_node_num_keys(node);

  if (child_num == num_keys) {
    return internal_node_right_child(node);
  }

  const void* cell = internal_node_cell_const(node, child_num);

  uint32_t child_page_num;

  memcpy(&child_page_num,
         (const unsigned char*)cell + INTERNAL_NODE_CHILD_OFFSET,
         INTERNAL_NODE_CHILD_SIZE);

  return child_page_num;
}

void set_internal_node_child(void* node, uint32_t child_num,
                             uint32_t child_page_num) {
  uint32_t num_keys = internal_node_num_keys(node);

  if (child_num == num_keys) {
    set_internal_node_right_child(node, child_page_num);
  } else {
    void* cell = internal_node_cell(node, child_num);

    memcpy((unsigned char*)cell + INTERNAL_NODE_CHILD_OFFSET, &child_page_num,
           INTERNAL_NODE_CHILD_SIZE);
  }
}
void initialize_internal_node(void* node) {
  set_node_type(node, NODE_INTERNAL);
  set_node_root(node, false);
  set_node_parent(node, INVALID_PAGE_NUM);
  set_internal_node_num_keys(node, 0);
  set_internal_node_right_child(node, INVALID_PAGE_NUM);
}

bool validate_root_internal(const void* node) {
  if (node == NULL) {
    return false;
  }

  if (get_node_type(node) != NODE_INTERNAL) {
    return false;
  }

  if (!is_node_root(node) || get_node_parent(node) != INVALID_PAGE_NUM) {
    return false;
  }

  uint32_t num_keys = internal_node_num_keys(node);

  if (num_keys < 1 || num_keys > INTERNAL_NODE_MAX_CELLS ||
      internal_node_right_child(node) == INVALID_PAGE_NUM) {
    return false;
  }

  return true;
}

uint32_t leaf_node_max_key(const void* node) {
  uint32_t num_cells = leaf_node_num_cells(node);

  uint32_t last_cell_num = num_cells - 1;

  return leaf_node_key(node, last_cell_num);
}

bool validate_root_node(const void* node) {}

uint32_t internal_node_find_child(const void* node, uint32_t key) {
  uint32_t num_keys = internal_node_num_keys(node);

  int32_t left = 0;

  int32_t right = (int32_t)num_keys - 1;

  uint32_t ans = num_keys;

  while (left <= right) {
    int32_t mid = left + (right - left) / 2;

    uint32_t mid_key = internal_node_key(node, (uint32_t)mid);

    if (mid_key >= key) {
      ans = (uint32_t)mid;
      right = mid - 1;
    } else {
      left = mid + 1;
    }
  }

  return ans;
}

bool create_new_root(Table* table, uint32_t left_child_page_num,
                     uint32_t right_child_page_num) {
  if (!is_valid_table(table) ||
      right_child_page_num >= table->pager->num_pages ||
      left_child_page_num >= table->pager->num_pages) {
    return false;
  }

  void* root_node = get_valid_root_leaf(table);

  if (root_node == NULL) {
    return false;
  }

  void* right_child = get_page(table->pager, right_child_page_num);

  if (right_child == NULL) {
    return false;
  }

  void* left_child = get_page(table->pager, left_child_page_num);

  if (left_child == NULL) {
    return false;
  }

  // Move the original root's contents into the new left leaf.
  memcpy(left_child, root_node, PAGE_SIZE);

  // Clear the root flag inherited from the original root.
  set_node_root(left_child, false);

  // Use the largest key in the left leaf as the separator key.
  uint32_t left_child_max_key = leaf_node_max_key(left_child);

  // Reuse the original root page as an internal node.
  initialize_internal_node(root_node);

  set_node_root(root_node, true);

  // Configure the new root with two children and one separator key.
  // Store the left child and its maximum key in the first cell,
  // and the right child in the node header to guide future searches.
  set_internal_node_num_keys(root_node, 1);

  set_internal_node_child(root_node, 0, left_child_page_num);

  set_internal_node_key(root_node, 0, left_child_max_key);

  set_internal_node_right_child(root_node, right_child_page_num);

  // Connect both leaf children back to the root.
  set_node_parent(left_child, table->root_page_num);
  set_node_parent(right_child, table->root_page_num);

  return true;
}

static void leaf_node_shift_right(void* node, uint32_t cell_num) {
  uint32_t num_cells = leaf_node_num_cells(node);

  if (cell_num >= num_cells) {
    return;
  }

  const void* src = leaf_node_cell_const(node, cell_num);

  void* dest = leaf_node_cell(node, cell_num + 1);

  memmove(dest, src, LEAF_NODE_CELL_SIZE * (num_cells - cell_num));
}

// Shift all cells after cell_num one position to the left.
static void leaf_node_shift_left(void* node, uint32_t cell_num) {
  uint32_t num_cells = leaf_node_num_cells(node);

  // No shifting is needed if the leaf is empty
  // or the target is the last cell or beyond.
  if (num_cells == 0 || cell_num >= num_cells - 1) {
    return;
  }

  const void* src = leaf_node_cell_const(node, cell_num + 1);

  void* dest = leaf_node_cell(node, cell_num);

  memmove(dest, src, LEAF_NODE_CELL_SIZE * (num_cells - cell_num - 1));
}

static LeafInsertResult validate_leaf_insert_input(const void* node,
                                                   const Row* row) {
  if (node == NULL || row == NULL) {
    return LEAF_INSERT_INVALID;
  }

  if (get_node_type(node) != NODE_LEAF) {
    return LEAF_INSERT_INVALID;
  }

  if (leaf_node_num_cells(node) > LEAF_NODE_MAX_CELLS) {
    return LEAF_INSERT_INVALID;
  }

  return LEAF_INSERT_SUCCESS;
}

static LeafInsertResult is_valid_insert_position(const void* node,
                                                 uint32_t cell_num,
                                                 uint32_t key) {
  uint32_t num_cells = leaf_node_num_cells(node);

  if (cell_num > num_cells) {
    return LEAF_INSERT_INVALID;
  }

  // Validate the previous key.
  if (cell_num > 0) {
    uint32_t prev_key = leaf_node_key(node, cell_num - 1);

    if (prev_key == key) {
      return LEAF_INSERT_DUPLICATE_KEY;
    }

    if (prev_key > key) {
      return LEAF_INSERT_INVALID;
    }
  }

  // Validate the next key.
  if (cell_num < num_cells) {
    uint32_t next_key = leaf_node_key(node, cell_num);

    if (next_key == key) {
      return LEAF_INSERT_DUPLICATE_KEY;
    }

    if (next_key < key) {
      return LEAF_INSERT_INVALID;
    }
  }

  // Check capacity after validating the key.
  if (num_cells == LEAF_NODE_MAX_CELLS) {
    return LEAF_INSERT_FULL;
  }

  return LEAF_INSERT_SUCCESS;
}

static void leaf_node_insert_unchecked(void* node, uint32_t cell_num,
                                       const Row* row) {
  uint32_t num_cells = leaf_node_num_cells(node);

  leaf_node_shift_right(node, cell_num);

  set_leaf_node_key(node, cell_num, row->id);

  void* dest = leaf_node_value(node, cell_num);
  serialize_row(row, dest);

  set_leaf_node_num_cells(node, num_cells + 1);
}

static void leaf_node_redistribute(void* old_node, void* new_node,
                                   uint32_t cell_num, const Row* row) {
  for (int32_t i = LEAF_NODE_MAX_CELLS; i >= 0; --i) {
    uint32_t logical_idx = (uint32_t)i;
    uint32_t destination_cell_num = logical_idx;

    void* destination_node = old_node;

    // Determine whether the record belongs to the left or right half.
    if (logical_idx >= LEAF_NODE_LEFT_SPLIT_COUNT) {
      destination_node = new_node;
      destination_cell_num -= LEAF_NODE_LEFT_SPLIT_COUNT;
    }

    // Retrieve the destination cell address.
    void* destination_cell =
        leaf_node_cell(destination_node, destination_cell_num);

    if (logical_idx == cell_num) {
      // Write the new record's key and value.
      memcpy(destination_cell, &row->id, LEAF_NODE_KEY_SIZE);
      serialize_row(row,
                    (unsigned char*)destination_cell + LEAF_NODE_VALUE_OFFSET);
    } else {
      uint32_t source_cell_num =
          (logical_idx > cell_num) ? logical_idx - 1 : logical_idx;

      const void* source_cell = leaf_node_cell_const(old_node, source_cell_num);

      // Copy the entire cell unless it is already in place.
      if (destination_cell != source_cell) {
        memcpy(destination_cell, source_cell, LEAF_NODE_CELL_SIZE);
      }
    }
  }

  // Update the number of occupied cells in both leaves
  set_leaf_node_num_cells(old_node, LEAF_NODE_LEFT_SPLIT_COUNT);
  set_leaf_node_num_cells(new_node, LEAF_NODE_RIGHT_SPLIT_COUNT);
}
