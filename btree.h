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

// Internal node header constants
#define INTERNAL_NODE_NUM_KEYS_SIZE sizeof(uint32_t)
#define INTERNAL_NODE_NUM_KEYS_OFFSET COMMON_NODE_HEADER_SIZE

#define INTERNAL_NODE_RIGHT_CHILD_SIZE sizeof(uint32_t)

#define INTERNAL_NODE_RIGHT_CHILD_OFFSET \
  (INTERNAL_NODE_NUM_KEYS_OFFSET + INTERNAL_NODE_NUM_KEYS_SIZE)

#define INTERNAL_NODE_HEADER_SIZE \
  (INTERNAL_NODE_RIGHT_CHILD_OFFSET + INTERNAL_NODE_RIGHT_CHILD_SIZE)

// Internal node cell constants
#define INTERNAL_NODE_CHILD_SIZE sizeof(uint32_t)

#define INTERNAL_NODE_CHILD_OFFSET 0

#define INTERNAL_NODE_KEY_SIZE sizeof(uint32_t)

#define INTERNAL_NODE_KEY_OFFSET \
  (INTERNAL_NODE_CHILD_OFFSET + INTERNAL_NODE_CHILD_SIZE)

#define INTERNAL_NODE_CELL_SIZE \
  (INTERNAL_NODE_CHILD_SIZE + INTERNAL_NODE_KEY_SIZE)

// Storage capacity constants
#define INTERNAL_NODE_SPACE_FOR_CELLS (PAGE_SIZE - INTERNAL_NODE_HEADER_SIZE)

#define INTERNAL_NODE_MAX_CELLS \
  (INTERNAL_NODE_SPACE_FOR_CELLS / INTERNAL_NODE_CELL_SIZE)

typedef enum { NODE_INTERNAL, NODE_LEAF } NodeType;

typedef enum {
  LEAF_INSERT_SUCCESS,
  LEAF_INSERT_DUPLICATE_KEY,
  LEAF_INSERT_FULL,
  LEAF_INSERT_INVALID
} LeafInsertResult;

// Contract conventions
// A page is a live PAGE_SIZE-byte buffer. Page numbers are logical.
// A sorted leaf has an in-range count and initialized records with
// strictly increasing keys. A slot may be unused even when it fits.
// Raw accessors assume their Requires clauses. A stored link alone
// does not establish that its target exists.

// -----------------------------------------------------------------------------
// Common Node Accessors
// -----------------------------------------------------------------------------

// Read the node type stored in the given node's header.
//
// Parameters:
//   - node: The node whose type is retrieved.
//
// Requires:
//   - node points to a readable common header.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the node type stored in node's header.
NodeType get_node_type(const void* node);

// Set the type of the given node
//
// Parameters:
//   - node: The node whose type is updated.
//   - type: The new node type.
//
// Requires:
//   - node points to a writable common header.
//   - type is either NODE_LEAF or NODE_INTERNAL.
//
// Modifies:
//   - The node type in node's header.
//
// Ensures:
//   - get_node_type(node) == type.
void set_node_type(void* node, NodeType type);

// Check whether the given node is marked as the root.
//
// Parameters:
//   - node: The node whose root flag is checked.
//
// Requires:
//   - node points to a readable common header.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns true if the stored root flag is nonzero;
//     otherwise, returns false.
bool is_node_root(const void* node);

// Set the root flag of a given node.
//
// Parameters:
//   - node: The node whose root flag is updated.
//   - is_root:  Whether the node should be marked as the root.
//
// Requires:
//   - node points to a writable common header.
//
// Modifies:
//   - The root flag in node's header.
//
// Ensures:
//   - is_node_root(node) == is_root.
void set_node_root(void* node, bool is_root);

// Read the logical page number of the given node's parent.
//
// Parameters:
//   - node: The node whose parent reference is retrieved.
//
// Requires:
//   - node points to a readable common node header.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the parent page number stored in node's header.
//   - Returns INVALID_PAGE_NUM if the stored parent reference
//     indicates no parent.
uint32_t get_node_parent(const void* node);

// Set the parent page number of the given node.
//
// Parameters:
//   - node: The node whose parent reference is updated.
//   - parent_page_num: Logical page number of the node's parent,
//     or INVALID_PAGE_NUM if the node has no parent.
//
// Requires:
//   - node points to a writable common header.
//
// Modifies:
//   - The parent reference in node's header.
//
// Ensures:
//   - get_node_parent(node) == parent_page_num
void set_node_parent(void* node, uint32_t parent_page_num);

// -----------------------------------------------------------------------------
// Leaf Node Header Accessors
// -----------------------------------------------------------------------------

// Read the number of occupied cells in the given leaf node.
//
// Parameters:
//   - node: The leaf node whose cell count is retrieved.
//
// Requires:
//   - node points to a readable leaf node header.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Return the number of total valid cells in a leaf node.
uint32_t leaf_node_num_cells(const void* node);

// Set the number of occupied cells in the given leaf node.
//
// Parameters:
//   - node: The leaf node whose cell count is updated.
//   - num_cells: The new number of occupied cells.
//
// Requires:
//   - node points to a writable leaf header.
//   - num_cells <= LEAF_NODE_MAX_CELLS.
//
// Modifies:
//   - The cell count in node's header.
//
// Ensures:
//   - leaf_node_num_cells(node) == num_cells.
void set_leaf_node_num_cells(void* node, uint32_t num_cells);

// Read the logical page number of the next leaf node.
//
// Parameters:
//   - node: The leaf node whose next leaf reference is retrieved.
//
// Requires:
//   - node points to a readable leaf header.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the next leaf page number stored in node's header.
//   - INVALID_PAGE_NUM represents the absence of a next leaf.
uint32_t leaf_node_next_leaf(const void* node);

// Update the logical page number of the next leaf node.
//
// Parameters:
//   - node: The leaf node whose next leaf reference is updated.
//   - next_leaf: Logical page number of the next leaf node,
//     or INVALID_PAGE_NUM if there is no next leaf.
//
// Requires:
//   - node points to a writable leaf node header.
//
// Modifies:
//   - The next leaf reference in node's header.
//
// Ensures:
//   - leaf_node_next_leaf(node) == next_leaf.
void set_leaf_node_next_leaf(void* node, uint32_t next_leaf);

// -----------------------------------------------------------------------------
// Leaf Node Cell Accessors
// -----------------------------------------------------------------------------

// Return a writable pointer to the specified leaf cell slot.
//
// Parameters:
//   - node: The leaf node containing the cell slot.
//   - cell_num: Zero-based index of the cell slot.
//
// Requires:
//   - node points to a writable leaf page.
//   - cell_num < LEAF_NODE_MAX_CELLS.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns a writable borrowed pointer to the specified cell slot within a
//   leaf node.
void* leaf_node_cell(void* node, uint32_t cell_num);

// Return a read-only pointer to the specified leaf cell slot.
//
// Parameters:
//   - node: The leaf node containing the cell slot.
//   - cell_num: Zero-based index of the cell slot.
//
// Requires:
//   - node points to a readable leaf page.
//   - cell_num < LEAF_NODE_MAX_CELLS.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns a read-only borrowed pointer to the specified leaf cell slot.
const void* leaf_node_cell_const(const void* node, uint32_t cell_num);

// Read the key stored in the specified leaf cell.
//
// Parameters:
//   - node: The leaf node containing the cell.
//   - cell_num: Zero-based index of the cell.
//
// Requires:
//   - node points to a readable leaf page.
//   - cell_num < LEAF_NODE_MAX_CELLS.
//   - The key in the specified cell is initialized.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the key sorted in the specified leaf cell.
uint32_t leaf_node_key(const void* node, uint32_t cell_num);

// Set the key of the specified leaf cell slot.
//
// Parameters:
//   - node: The leaf node containing the cell slot.
//   - cell_num: Zero-based slot index of the cell slot.
//   - key: The new key.
//
// Requires:
//   - node points to a writable leaf page.
//   - cell_num < LEAF_NODE_MAX_CELLS.
//
// Modifies:
//   - Only the key field of the selected slot.
//
// Ensures:
//   - leaf_node_key(node, cell_num) == key
void set_leaf_node_key(void* node, uint32_t cell_num, uint32_t key);

// Return a writable pointer to the serialized row field.
//
// Parameters:
//   - node: The leaf node containing the cell slot.
//   - cell_num: Zero-based slot index of the cell slot.
//
// Requires:
//   - node points to a writable leaf page.
//   - cell_num < LEAF_NODE_MAX_CELLS.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns a writable borrowed pointer to the serialized row
//     field of the specified cell slot.
void* leaf_node_value(void* node, uint32_t cell_num);

// Return the largest key in a non-empty leaf node.
//
// Parameters:
//   - node: The leaf node whose largest key is retrieved.
//
// Requires:
//   - node points to a readable leaf page.
//   - The leaf contains between 1 and LEAF_NODE_MAX_CELLS occupied cells.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the largest key among the occupied cells.
uint32_t leaf_node_max_key(const void* node);

// -----------------------------------------------------------------------------
// Leaf Node Initialization and Validation
// -----------------------------------------------------------------------------

// Initialize the given page as an empty, non-root leaf node.
//
// Parameters:
//   - node: The page to initialize as a leaf node.
//
// Requires:
//   - node points to a writable PAGE_SIZE-byte buffer.
//
// Modifies:
//   - The leaf node header.
//
// Ensures:
//   - get_node_type(node) == NODE_LEAF.
//   - is_node_root(node) == false.
//   - leaf_node_num_cells(node) == 0.
//   - get_node_parent(node) == INVALID_PAGE_NUM.
//   - leaf_node_next_leaf(node) == INVALID_PAGE_NUM.
void initialize_leaf_node(void* node);

// Validate the local struture of a root leaf node.
//
// Parameters:
//   - node: The candidate root leaf node.
//
// Requires:
//   - node is NULL or points to a readable PAGE_SIZE-BYTE buffer.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns true if all of the following conditions hold:
//       - node is not NULL.
//       - get_node_type(node) == NODE_LEAF.
//       - is_node_root(node) == true.
//       - get_node_parent(node) == INVALID_PAGE_NUM.
//       - leaf_node_num_cells(node) <= LEAF_NODE_MAX_CELLS.
//   - Returns false otherwise.
//   - Does not validate cell contents or follow page references.
bool validate_root_leaf(const void* node);

// -----------------------------------------------------------------------------
// Leaf Node Search
// -----------------------------------------------------------------------------

// Find the insertion position for the given key in a leaf
// node using binary search.
//
// Parameters:
//   - node: The leaf node to search.
//   - key: Target key.
//
// Requires:
//   - node points to a readable leaf page.
//   - leaf_node_num_cells(node) <= LEAF_NODE_MAX_CELLS.
//   - All occupied cells have initialized keys in ascending order.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the index of the first occupied cell whose key
//     is greater than or equal to key.
//   - Returns leaf_node_num_cells(node) if no such cell exists.
uint32_t leaf_node_find(const void* node, uint32_t key);

// Find the occupied cell containing the given key using binary search.
//
// Parameters:
//   - node: The leaf node to search.
//   - key: Target key.
//
// Requires:
//   - node is NULL or points to a readable PAGE_SIZE-byte buffer.
//   - If node is a leaf with a valid cell count, all occupied
//     cells have initialized keys in ascending order.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the index of the occupied cell containing key.
//   - Returns INVALID_CELL_NUM if:
//       - node is NULL.
//       - node is not a leaf node.
//       - The cell count exceeds LEAF_NODE_MAX_CELLS.
//       - The key does not exist.
uint32_t leaf_node_find_exact(const void* node, uint32_t key);

// -----------------------------------------------------------------------------
// Leaf Node Insertion
// -----------------------------------------------------------------------------

// Insert a row into a leaf node in sorted key order without splitting.
//
// Parameters:
//   - node: Destination leaf node.
//   - row: The row to insert, using key = row->id.
//
// Requires:
//   - node is NULL or points to a writable PAGE_SIZE-byte buffer.
//   - If node is a leaf with a valid cell count, its occupied cells have
//   initialized keys in strictly increasing order.
//   - row is NULL or points to a readable, initialized Row that does not
//   overlap node's storage.
//
// Modifies:
//   - The affected leaf cells and cell count.
//
// Ensures:
//   - LEAF_INSERT_SUCCESS: Inserts the row in sorted key order
//     and increments the cell count by one.
//   - LEAF_INSERT_INVALID: NULL input, non-leaf node,
//     or cell count exceeding LEAF_NODE_MAX_CELLS.
//   - LEAF_INSERT_DUPLICATE_KEY: The key already exists.
//   - LEAF_INSERT_FULL: The key is unique, but the leaf is full.
//   - On failure, the leaf remains unchanged.
LeafInsertResult leaf_node_insert(void* node, const Row* row);

// Insert a row at the known, specified leaf cell position without splitting.
//
// Parameters:
//   - node: Destination leaf node.
//   - cell_num: Zero-based proposed insertion index.
//   - row: The row to insert, using key = row->id.
//
// Requires:
//   - node is NULL or points to a writable PAGE_SIZE-byte buffer.
//   - If node is a leaf with a valid cell count, its occupied
//     cells have initialized keys in strictly increasing order.
//   - row is NULL or points to a readable, initialized Row
//     that does not overlap node's storage.
//
// Modifies:
//   - The affected leaf cells and cell count.
//
// Ensures:
//   - LEAF_INSERT_SUCCESS: Inserts the row at cell_num,
//     preserves sorted key order, and increments the cell count.
//   - LEAF_INSERT_INVALID: NULL input, non-leaf node,
//     excessive cell count, or invalid insertion position.
//   - LEAF_INSERT_DUPLICATE_KEY: The key matches an adjacent key
//     detected during insertion position validation.
//   - LEAF_INSERT_FULL: The insertion position and key are valid,
//     but the leaf is full.
//   - On failure, the leaf remains unchanged.
LeafInsertResult leaf_node_insert_at(void* node, uint32_t cell_num,
                                     const Row* row);

// -----------------------------------------------------------------------------
// Leaf Node Deletion
// -----------------------------------------------------------------------------

// Delete the record containing the given key without rebalancing.
//
// Parameters:
//   - node: The leaf node from which the record is removed.
//   - key: The key of the record to remove.
//
// Requires:
//   - node is NULL or points to a writable PAGE_SIZE-byte buffer.
//   - If node is a leaf with an valid cell count, its occupied cells have
//     initialized keys in strictly increasing order.
//
// Modifies:
//   - The affected leaf cells and cell count.
//
// Ensures:
//   - Returns true if the record is removed.
//   - On success, subsequent cells shift left, sorted key order
//     is preserved, and the cell count decreases by one.
//   - Returns false if node is NULL, is not a leaf,
//     has an excessive cell count, or does not contain key.
//   - On failure, the leaf remains unchanged.
bool leaf_node_delete(void* node, uint32_t key);

// Delete the record at the specified leaf cell index without rebalancing.
//
// Parameters:
//   - node: The leaf node from which the record is removed.
//   - cell_num: Zero-based index of the record to remove.
//
// Requires:
//   - node is NULL or points to a writable PAGE_SIZE-byte buffer.
//
// Modifies:
//   - The affected leaf cells and cell count.
//
// Ensures:
//   - Returns true if the record was removed. Later cells shift left and the
//     count decreases by one.
//   - Returns false if node is NULL, is not a leaf, has an excessive cell
//   count, or cell_num is outside the occupied cell range.
//   - On failure, the leaf remains unchanged.
bool leaf_node_delete_at(void* node, uint32_t cell_num);

// -----------------------------------------------------------------------------
// Leaf Node Splitting
// -----------------------------------------------------------------------------

// Split a full leaf node and insert a new row in sorted key order.
//
// Parameters:
//   - table: Table containing the leaf node.
//   - old_page_num: Logical page number of the leaf to split.
//   - cell_num: Zero-based insertion position of the new row.
//   - row: The row to insert, using key = row->id.
//
// Requires:
//   - table is NULL or points to a live Table whose pager is NULL or points to
//     a live Pager.
//   - row is NULL or points to a readable, initialized Row
//     that does not overlap any modified page.
//   - For a full target leaf, keys are sorted and the root flag, parent
//     reference, and next leaf reference are consistent with the tree.
//   - For a non-NULL row and the cell_num is within the insertion range, its
//     key must be unique and cell_num must be its sorted position.
//
// Modifies:
//   - Pager state, split leaves and, for a root split, the root page. The
//     table row count is unchanged.
//
// Ensures:
//   - On success, returns true:
//       - All existing records and the new row are distributed
//         across two linked leaves in sorted key order.
//       - The leaf sibling chain is preserved.
//       - For a root split, the original root becomes an internal root.
//       - For a non-root split, parent updates are left to the caller.
//   - On failure, returns false:
//       - Allocation failures leave existing tree nodes unchanged.
//       - Failures after redistribution may leave modified pages.
//   - table->num_rows remains unchanged.
bool leaf_node_split_and_insert(Table* table, uint32_t old_page_num,
                                uint32_t cell_num, const Row* row);

// -----------------------------------------------------------------------------
// Internal Node Header Accessors
// -----------------------------------------------------------------------------

// Read the number of separator keys in the given internal node.
//
// Parameters:
//   - node: The internal node whose key count is retrieved.
//
// Requires:
//   - node points to a readable internal node header.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the key count stored in node'sheader.
uint32_t internal_node_num_keys(const void* node);

// Set the number of separator keys in the given internal node.
//
// Parameters:
//   - node: The internal node whose key count is updated.
//   - num_keys: The new number of separator keys.
//
// Requires:
//   - node points to a writable internal node header.
//   - num_keys <= INTERNAL_NODE_MAX_CELLS.
//
// Modifies:
//   - The key count in node's header.
//
// Ensures:
//   - internal_node_num_keys(node) == num_keys.
void set_internal_node_num_keys(void* node, uint32_t num_keys);

// Read the logical page number of the rightmost child.
//
// Parameters:
//   - node: The internal node whose rightmost child is retrieved.
//
// Requires:
//   - node points to a readable internal node header.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the rightmost child page number stored in node's header.
//   - INVALID_PAGE_NUM represents the absence of a rightmost child.
uint32_t internal_node_right_child(const void* node);

// Set the logical page number of the rightmost child.
//
// Parameters:
//   - node: The internal node whose rightmost child reference is updated.
//   - right_child: Logical page number of the rightmost child, or
//   INVALID_PAGE_NUM if there is no rightmost child.
//
// Requires:
//   - node points to a writable internal node header.
//
// Modifies:
//   - The rightmost child reference in node's header.
//
// Ensures:
//   - internal_node_right_child(node) == right_child.
void set_internal_node_right_child(void* node, uint32_t right_child);

// -----------------------------------------------------------------------------
// Internal Node Cell Accessors
// -----------------------------------------------------------------------------

// Return a writable pointer to the specified internal cell slot.
//
// Parameters:
//   - node: The internal node containing the cell slot.
//   - cell_num: Zero-based index of the cell slot.
//
// Requires:
//   - node points to a writable internal page.
//   - cell_num < INTERNAL_NODE_MAX_CELLS.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns a writable borrowed pointer to the specified cell slot.
void* internal_node_cell(void* node, uint32_t cell_num);

// Return a read-only pointer to the specified internal cell slot.
//
// Parameters:
//   - node: The internal node containing the cell slot.
//   - cell_num: Zero-based index of the cell slot.
//
// Requires:
//   - node points to a readable internal page.
//   - cell_num < INTERNAL_NODE_MAX_CELLS.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns a read-only borrowed pointer to the specified cell slot.
const void* internal_node_cell_const(const void* node, uint32_t cell_num);

// Read the separator key stored in the specified internal cell.
//
// Parameters:
//   - node: The internal node containing the cell.
//   - cell_num: Zero-based index of the cell.
//
// Requires:
//   - node points to a readable internal page.
//   - cell_num < INTERNAL_NODE_MAX_CELLS and the key is initialized.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the separator key stored in the specfied cell.
uint32_t internal_node_key(const void* node, uint32_t cell_num);

// Set the separator key of the specified internal cell slot.
//
// Parameters:
//   - node: The internal node containing the cell slot.
//   - cell_num: Zero-based index of the cell slot.
//   - node_key: New separator key.
//
// Requires:
//   - node points to a writable internal page.
//   - cell_num < INTERNAL_NODE_MAX_CELLS.
//
// Modifies:
//   - Only the key field of the selected slot.
//
// Ensures:
//   - internal_node_key(node, cell_num) == node_key.
void set_internal_node_key(void* node, uint32_t cell_num, uint32_t node_key);

// -----------------------------------------------------------------------------
// Internal Node Child Accessors
// -----------------------------------------------------------------------------

// Return the logical page number of the specified child.
//
// Parameters:
//   - node: The internal node containing the child reference.
//   - child_num: Zero-based index of the child.
//
// Requires:
//   - node points to a readable internal page.
//   - child_num <= num_keys <= INTERNAL_NODE_MAX_CELLS.
//   - The specified child reference is initialized.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the stored child page number.
//   - If child_num equals the key count, returns the rightmost child page
//   number.
//   - Does not check whether the child page exists.
uint32_t internal_node_child(const void* node, uint32_t child_num);

// Set the logical page number of the specified child.
//
// Parameters:
//   - node: The internal node containing the child reference.
//   - child_num: Zero-based index of the child.
//   - child_page_num: The new child page number.
//
// Requires:
//   - node points to a writable internal page.
//   - child_num <= num_keys <= INTERNAL_NODE_MAX_CELLS.
//
// Modifies:
//   - The selected child reference.
//
// Ensures:
//   - internal_node_child(node, child_num) == child_page_num.
//   - If child_num equals the key count, updates the rightmost child reference
//   in the header.
void set_internal_node_child(void* node, uint32_t child_num,
                             uint32_t child_page_num);

// -----------------------------------------------------------------------------
// Internal Node Initialization and Validation
// -----------------------------------------------------------------------------

// Intialize the given page as an emtpy, non-root internal node.
//
// Parameters:
//   - node: The page to initialize as an internal node.
//
// Requires:
//   - node points to a writable PAGE_SIZE-byte buffer.
//
// Modifies:
//   - The internal node header.
//
// Ensures:
//   - get_node_type(node) == NODE_INTERNAL.
//   - is_node_root(node) == false.
//   - internal_node_num_keys(node) == 0.
//   - get_node_parent(node) == INVALID_PAGE_NUM.
//   - internal_node_right_child(node) == INVALID_PAGE_NUM.
void initialize_internal_node(void* node);

// Validate the local structure of an internal root node.
//
// Parameters:
//   - node: Candidate internal root node.
//
// Requires:
//   - node is NULL or points to a readable PAGE_SIZE-byte buffer.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns true if all of the following conditions hold:
//       - node is not NULL.
//       - The node type is NODE_INTERNAL.
//       - The root flag is set.
//       - The parent page number is INVALID_PAGE_NUM.
//       - The key count is between 1 and INTERNAL_NODE_MAX_CELLS.
//       - The rightmost child is not INVALID_PAGE_NUM.
//   - Returns false otherwise.
//   - Does not validate cell contents or child pages.
bool validate_root_internal(const void* node);

// -----------------------------------------------------------------------------
// Root Node Validation
// -----------------------------------------------------------------------------

// Validate the local structure of a root node.
//
// Parameters:
//   - node: The root node to validate.
//
// Requires:
//   - node is NULL or points to a readable node header.
//
// Modifies:
//   - Nothing.
//
// Returns:
//   - true if the node satisfies the required root invariants;
//     false otherwise.
bool validate_root_node(const void* node);

// -----------------------------------------------------------------------------
// Internal Node Search
// -----------------------------------------------------------------------------

// Find the index of the child that may contain the given key.
//
// Parameters:
//   - node: Internal node to search.
//   - key: Target key.
//
// Requires:
//   - node points to a readable internal page.
//   - num_keys <= INTERNAL_NODE_MAX_CELLS and all occupied separator keys are
//     initialized and sorted in ascending order.
//
// Modifies:
//   - Nothing.
//
// Ensures:
//   - Returns the first separator index whose key is >= target_key, or num_keys
//   for the rightmost child.
//   - The result is a child index, not a page number.
uint32_t internal_node_find_child(const void* node, uint32_t key);

// -----------------------------------------------------------------------------
// Tree Structural Operations
// -----------------------------------------------------------------------------

// Convert a split root leaf into a internal root with two leaf children.
//
// Parameters:
//   - table: Table containing the split root.
//   - left_child_page_num: Logical page number of the preallocated left child.
//   - right_child_page_num: Logical page number of the right leaf.
//
// Requires:
//   - table is NULL or points to a live Table with a live or NULL pager.
//   - For existing pages, the two children and root must be distinct. The left
//     page must be safe to overwrite.
//   - The split root holds the nonempty sorted left half and links to the non-
//     root right leaf. All left keys are smaller than all right keys.
//
// Modifies:
//   - Pager cache, the root page, and both child pages.
//
// Ensures:
//   - On success, returns true:
//       - The original root becomes an internal root with one separator key.
//       - The separator key equals the largest key in the left child.
//       - Both leaf children reference the root as their parent.
//       - The root page number remains unchanged.
//   - On failure, returns false without modifying existing tree nodes.
bool create_new_root(Table* table, uint32_t left_child_page_num,
                     uint32_t right_child_page_num);

#endif  // BTREE_H