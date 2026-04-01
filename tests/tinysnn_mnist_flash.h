#ifndef TINYSNN_MNIST_FLASH_H
#define TINYSNN_MNIST_FLASH_H

#include <stdint.h>

#define TINYSNN_MNIST_FLASH_OFFSET 0x00400000UL
#define TINYSNN_MNIST_FLASH_MAGIC 0x4d4e5354u
#define TINYSNN_MNIST_FLASH_VERSION 1u
#define TINYSNN_MNIST_FLASH_INPUT_DIM 784u

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t sample_count;
  uint32_t input_dim;
  uint32_t record_bytes;
  uint32_t label_encoding;
  uint32_t reserved0;
  uint32_t reserved1;
} tinysnn_mnist_flash_header_t;

typedef struct {
  uint8_t input[TINYSNN_MNIST_FLASH_INPUT_DIM];
  uint32_t label;
} tinysnn_mnist_flash_record_t;

enum {
  TINYSNN_MNIST_LABEL_ENCODING_DIGIT = 0u,
};

#endif
