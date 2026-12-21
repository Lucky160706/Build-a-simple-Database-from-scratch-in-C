#ifndef BTREE_H
#define BTREE_H

#include <stdint.h>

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

// Sentinel for an invalid page number.
#define INVALID_PAGE_NUM UINT32_MAX

typedef enum { NODE_INTERNAL, NODE_LEAF } NodeType;

#endif  // BTREE_H