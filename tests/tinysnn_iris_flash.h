#ifndef TINYSNN_IRIS_FLASH_H
#define TINYSNN_IRIS_FLASH_H

#include <stdint.h>

#define TINYSNN_IRIS_FLASH_OFFSET 0x00200000UL
#define TINYSNN_IRIS_FLASH_MAGIC 0x49524953u
#define TINYSNN_IRIS_FLASH_VERSION 1u
#define TINYSNN_IRIS_FLASH_INPUT_DIM 4u

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t sample_count;
  uint32_t input_dim;
  uint32_t record_bytes;
  uint32_t label_encoding;
  uint32_t reserved0;
  uint32_t reserved1;
} tinysnn_iris_flash_header_t;

typedef struct {
  int32_t input[TINYSNN_IRIS_FLASH_INPUT_DIM];
  uint32_t label;
} tinysnn_iris_flash_record_t;

enum {
  TINYSNN_IRIS_LABEL_ENCODING_SPECIES = 0u,
};

#endif
