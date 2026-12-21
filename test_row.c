#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "row.h"

int main(void) {
  Row original = {.id = 100, .username = "Alice", .email = "alice@email.com"};

  unsigned char buffer[ROW_SIZE];

  serialize_row(&original, buffer);

  Row restored = {0};

  deserialize_row(buffer, &restored);

  assert(original.id == restored.id);

  assert(strcmp(original.username, restored.username) == 0);

  assert(strcmp(original.email, restored.email) == 0);

  print_row(&restored);

  printf("All tests passed.\n");

  return 0;
}