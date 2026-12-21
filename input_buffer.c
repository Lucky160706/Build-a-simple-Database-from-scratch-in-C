#define _POSIX_C_SOURCE 200809L

#include "input_buffer.h"

#include <stdio.h>
#include <stdlib.h>

InputBuffer* new_input_buffer(void) {
  InputBuffer* input_buffer = (InputBuffer*)malloc(sizeof(InputBuffer));

  if (input_buffer == NULL) {
    return NULL;
  }
  input_buffer->buffer = NULL;
  input_buffer->buffer_length = 0;
  input_buffer->input_length = 0;

  return input_buffer;
}

void print_prompt(void) {
  printf("db > ");

  fflush(stdout);
}

bool read_input(InputBuffer* input_buffer) {
  ssize_t ret =
      getline(&input_buffer->buffer, &input_buffer->buffer_length, stdin);

  if (ret == -1) {
    return false;
  }

  if (ret > 0 && input_buffer->buffer[ret - 1] == '\n') {
    input_buffer->buffer[ret - 1] = '\0';
    ret--;
  }

  input_buffer->input_length = ret;

  return true;
}

void close_input_buffer(InputBuffer* input_buffer) {
  if (input_buffer == NULL) {
    return;
  }

  free(input_buffer->buffer);
  free(input_buffer);
}