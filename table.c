#include "table.h"

#include <stdio.h>
#include <stdlib.h>

Table* new_table(Pager* pager) {
  if (pager == NULL) {
    return NULL;
  }

  Table* table = (Table*)malloc(sizeof(Table));

  if (table == NULL) {
    return NULL;
  }

  table->num_rows = 0;

  table->pager = pager;

  table->root_page_num = 0;

  return table;
}

void free_table(Table* table) {
  if (table == NULL) {
    return;
  }

  free_pager(table->pager);

  free(table);
}

void* row_slot(Table* table, uint32_t row_num) {
  if (row_num >= TABLE_MAX_ROWS) {
    return NULL;
  }

  if (table == NULL) {
    return NULL;
  }

  uint32_t page_num = row_num / ROWS_PER_PAGE;
  void* page = get_page(table->pager, page_num);

  if (page == NULL) {
    return NULL;
  }

  uint32_t row_offset = row_num % ROWS_PER_PAGE;

  size_t byte_offset = row_offset * ROW_SIZE;

  return (unsigned char*)page + byte_offset;
}
