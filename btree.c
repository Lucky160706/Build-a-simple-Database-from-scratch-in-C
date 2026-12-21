#include "btree.h"

#include <string.h>

NodeType get_node_type(const void* node) {
  uint8_t type;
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