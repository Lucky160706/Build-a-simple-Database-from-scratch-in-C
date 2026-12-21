#include "btree.h"

#include <string.h>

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