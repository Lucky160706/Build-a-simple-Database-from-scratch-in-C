#ifndef BTREE_H
#define BTREE_H

#include <stdbool.h>
#include <stdint.h>

#include "pager.h"
#include "row.h"
#include "table.h"

// Node type field.
#define NODE_TYPE_SIZE sizeof(uint8_t)
#define NODE_TYPE_OFFSET 0

// Root flag field.
#define IS_ROOT_SIZE sizeof(uint8_t)
#define IS_ROOT_OFFSET (NODE_TYPE_OFFSET + NODE_TYPE_SIZE)

// Parent page number field.
#define PARENT_POINTER_SIZE sizeof(uint32_t)
#define PARENT_POINTER_OFFSET (IS_ROOT_OFFSET + IS_ROOT_SIZE)

// Total size of the common node header.
#define COMMON_NODE_HEADER_SIZE (PARENT_POINTER_OFFSET + PARENT_POINTER_SIZE)

// Sentinel for an invalid page/cell number.
#define INVALID_PAGE_NUM UINT32_MAX

#define INVALID_CELL_NUM UINT32_MAX

// Leaf node header layout.
#define LEAF_NODE_NUM_CELLS_SIZE sizeof(uint32_t)

#define LEAF_NODE_NUM_CELLS_OFFSET COMMON_NODE_HEADER_SIZE

#define LEAF_NODE_NEXT_LEAF_SIZE sizeof(uint32_t)
#define LEAF_NODE_NEXT_LEAF_OFFSET \
  (LEAF_NODE_NUM_CELLS_OFFSET + LEAF_NODE_NUM_CELLS_SIZE)

#define LEAF_NODE_HEADER_SIZE \
  (LEAF_NODE_NEXT_LEAF_OFFSET + LEAF_NODE_NEXT_LEAF_SIZE)

// Leaf node cell layout.
#define LEAF_NODE_KEY_SIZE sizeof(uint32_t)
#define LEAF_NODE_KEY_OFFSET 0

#define LEAF_NODE_VALUE_SIZE ROW_SIZE
#define LEAF_NODE_VALUE_OFFSET (LEAF_NODE_KEY_OFFSET + LEAF_NODE_KEY_SIZE)

#define LEAF_NODE_CELL_SIZE (LEAF_NODE_KEY_SIZE + LEAF_NODE_VALUE_SIZE)

// Leaf node storage capacity.
#define LEAF_NODE_SPACE_FOR_CELLS (PAGE_SIZE - LEAF_NODE_HEADER_SIZE)

#define LEAF_NODE_MAX_CELLS (LEAF_NODE_SPACE_FOR_CELLS / LEAF_NODE_CELL_SIZE)

#define LEAF_NODE_RIGHT_SPLIT_COUNT ((LEAF_NODE_MAX_CELLS + 1) / 2)
#define LEAF_NODE_LEFT_SPLIT_COUNT \
  (LEAF_NODE_MAX_CELLS + 1 - LEAF_NODE_RIGHT_SPLIT_COUNT)

typedef enum { NODE_INTERNAL, NODE_LEAF } NodeType;

typedef enum {
  LEAF_INSERT_SUCCESS,
  LEAF_INSERT_DUPLICATE_KEY,
  LEAF_INSERT_FULL,
  LEAF_INSERT_INVALID
} LeafInsertResult;

// Return the type of the given node.
NodeType get_node_type(const void* node);

// Set the type of the given node.
void set_node_type(void* node, NodeType type);

// Return whether the node is the root.
bool is_node_root(const void* node);

// Set the root flag of the given node.
void set_node_root(void* node, bool is_root);

// Return the logical page number of the parent node.
uint32_t get_node_parent(const void* node);

// Set the logical page number of the parent node.
void set_node_parent(void* node, uint32_t parent_page_num);

// Return the number of valid cells in a leaf node.
uint32_t leaf_node_num_cells(const void* node);

// Set the number of valid cells in a leaf node.
void set_leaf_node_num_cells(void* node, uint32_t num_cells);

// Return a pointer to the specified cell within a leaf node.
void* leaf_node_cell(void* node, uint32_t cell_num);

// Return a read-only borrowed pointer to the specified leaf cell.
const void* leaf_node_cell_const(const void* node, uint32_t cell_num);

// Return the key stored in the specified leaf cell.
uint32_t leaf_node_key(const void* node, uint32_t cell_num);

// Set the key stored in the specified leaf cell.
void set_leaf_node_key(void* node, uint32_t cell_num, uint32_t key);

// Return a pointer to the serialized row within a leaf cell.
void* leaf_node_value(void* node, uint32_t cell_num);

// Initialize the given page as an empty, non-root leaf node
// with no parent or next sibling.
// The page must already be allocated by the Pager.
void initialize_leaf_node(void* node);

// Validate the structure of a root leaf node.
bool validate_root_leaf(const void* node);

// Find the first cell whose key is greater than or equal to key.
// Return the cell count if no such cell exists.
// Assume node is a valid leaf node with sorted keys.
uint32_t leaf_node_find(const void* node, uint32_t key);

// Find the cell containing the exact key.
// Return INVALID_CELL_NUM if the node is invalid or the key is absent.
uint32_t leaf_node_find_exact(const void* node, uint32_t key);

// Insert a record while maintaining sorted key order.
// Return the insertion result.
LeafInsertResult leaf_node_insert(void* node, const Row* row);

// Delete the cell containing key.
// Return true on success or false if the key does not exist.
bool leaf_node_delete(void* node, uint32_t key);

// Insert a row at a known leaf cell position.
// Return the insertion result.
LeafInsertResult leaf_node_insert_at(void* node, uint32_t cell_num,
                                     const Row* row);

// Delete a record at the specified cell position.
// Return true on success.
bool leaf_node_delete_at(void* node, uint32_t cell_num);

// Return the logical page number of the next leaf node,
// or INVALID_PAGE_NUM if no next leaf exists.
uint32_t leaf_node_next_leaf(const void* node);

// Set the logical page number of the next leaf node.
void set_leaf_node_next_leaf(void* node, uint32_t next_leaf);

// Split a full leaf node and insert a new row.
// Return false if the operation fails.
bool leaf_node_split_and_insert(Table* table, uint32_t old_page_num,
                                uint32_t cell_num, const Row* row);

#endif  // BTREE_H