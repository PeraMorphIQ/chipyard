#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "mmio.h"
#include "spiflash.h"
#include "tinysnn/mnist_cerebras_artifact.h"
#include "tinysnn/tinysnn.h"
#include "tinysnn_mnist_flash.h"

#define TINYSNN_MNIST_PROGRESS_INTERVAL 100u
#define TINYSNN_MNIST_MAX_MISMATCH_PRINTS 20u

static void tinysnn_configure_default_spiflash(void) {
  spiflash_ffmt ffmt;

  ffmt.bits = 0;
  ffmt.fields.cmd_en = 1;
  ffmt.fields.addr_len = 4;
  ffmt.fields.pad_cnt = 0;
  ffmt.fields.cmd_proto = SPIFLASH_PROTO_SINGLE;
  ffmt.fields.addr_proto = SPIFLASH_PROTO_SINGLE;
  ffmt.fields.data_proto = SPIFLASH_PROTO_SINGLE;
  ffmt.fields.cmd_code = 0x13;
  ffmt.fields.pad_code = 0x00;
  configure_spiflash(ffmt);
}

static int tinysnn_validate_flash_header(const tinysnn_mnist_flash_header_t *header) {
  if (header->magic != TINYSNN_MNIST_FLASH_MAGIC) {
    printf("tinysnn-mnist-flash: bad magic 0x%08x\n", header->magic);
    return 1;
  }
  if (header->version != TINYSNN_MNIST_FLASH_VERSION) {
    printf("tinysnn-mnist-flash: unsupported version %u\n", header->version);
    return 2;
  }
  if (header->input_dim != TINYSNN_MNIST_FLASH_INPUT_DIM) {
    printf("tinysnn-mnist-flash: bad input_dim %u\n", header->input_dim);
    return 3;
  }
  if (header->record_bytes != sizeof(tinysnn_mnist_flash_record_t)) {
    printf("tinysnn-mnist-flash: bad record size %u\n", header->record_bytes);
    return 4;
  }
  if (header->label_encoding != TINYSNN_MNIST_LABEL_ENCODING_DIGIT) {
    printf("tinysnn-mnist-flash: bad label encoding %u\n", header->label_encoding);
    return 5;
  }
  if (header->sample_count == 0u) {
    printf("tinysnn-mnist-flash: dataset is empty\n");
    return 6;
  }
  return 0;
}

static void tinysnn_print_counts(SNN *snn) {
  uint32_t i;

  printf(" counts=[");
  for (i = 0; i < snn->last_output_count_len; ++i) {
    printf("%s%u", i == 0 ? "" : ",", snn->last_output_counts[i]);
  }
  printf("]");
}

int main(void) {
  uintptr_t flash_base = SPIFLASH_BASE_MEM + TINYSNN_MNIST_FLASH_OFFSET;
  volatile const tinysnn_mnist_flash_header_t *flash_header =
      (volatile const tinysnn_mnist_flash_header_t *)flash_base;
  volatile const tinysnn_mnist_flash_record_t *flash_records =
      (volatile const tinysnn_mnist_flash_record_t *)(flash_base + sizeof(tinysnn_mnist_flash_header_t));
  tinysnn_mnist_flash_header_t header;
  SNN *snn;
  uint32_t correct = 0;
  uint32_t mismatches = 0;
  uint32_t mismatch_prints = 0;
  uint32_t sample_idx;
  int rc;

  tinysnn_configure_default_spiflash();
  header = *flash_header;
  rc = tinysnn_validate_flash_header(&header);
  if (rc != 0) {
    return 1;
  }

  srand(1);
  snn = init_snn(TINYSNN_MNIST_FLASH_INPUT_DIM, 50u, RATE, RATE);
  if (snn == NULL) {
    printf("tinysnn-mnist-flash: init_snn failed\n");
    return 7;
  }

  if (add_layer(snn, 64u, LIF, FP(+1, 0, 50, 2), NULL, NULL) == NULL ||
      add_layer(snn, 10u, LIF, FP(+1, 0, 50, 2), NULL, NULL) == NULL) {
    printf("tinysnn-mnist-flash: add_layer failed\n");
    return 8;
  }

  rc = tinysnn_bind_cerebras(snn, &kTinySnnMnistCerebrasArtifact);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-mnist-flash: bind failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 9;
  }

  rc = tinysnn_program_cerebras(snn);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-mnist-flash: program failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 10;
  }
  printf("tinysnn-mnist-flash: init packets programmed count=%u\n",
         kTinySnnMnistCerebrasArtifact.init_count);

  printf("tinysnn-mnist-flash: loaded %u samples from flash offset 0x%08lx\n",
         header.sample_count,
         (unsigned long)TINYSNN_MNIST_FLASH_OFFSET);

  for (sample_idx = 0; sample_idx < header.sample_count; ++sample_idx) {
    volatile const tinysnn_mnist_flash_record_t *record = &flash_records[sample_idx];
    fp_t input[TINYSNN_MNIST_FLASH_INPUT_DIM];
    uint8_t label = (uint8_t)record->label;
    int predicted;
    uint32_t j;

    reset_network(snn);
    for (j = 0; j < TINYSNN_MNIST_FLASH_INPUT_DIM; ++j) {
      input[j] = FP_DIV(INT2FP(record->input[j]), INT2FP(255));
      input[j] = FP_DIV(
          FP_SUB(input[j], FP(+1, 0, 1307, 4)),
          FP(+1, 0, 3081, 4));
    }

    poisson_rate_encode(snn, input);
    rc = tinysnn_infer(snn);
    if (rc != TINYSNN_OK) {
      printf("tinysnn-mnist-flash: infer failed at sample %u rc=%d (%s)\n",
             sample_idx,
             rc,
             tinysnn_strerror(rc));
      return 11;
    }

    predicted = rate_decode_classify(snn);
    if (predicted == (int)label) {
      correct += 1u;
    } else {
      mismatches += 1u;
      if (mismatch_prints < TINYSNN_MNIST_MAX_MISMATCH_PRINTS) {
        printf("tinysnn-mnist-flash: sample=%u predicted=%d label=%u",
               sample_idx,
               predicted,
               label);
        tinysnn_print_counts(snn);
        printf("\n");
      }
      mismatch_prints += 1u;
    }

    if (((sample_idx + 1u) % TINYSNN_MNIST_PROGRESS_INTERVAL) == 0u) {
      printf("tinysnn-mnist-flash: progress=%u/%u correct=%u mismatches=%u\n",
             sample_idx + 1u,
             header.sample_count,
             correct,
             mismatches);
    }
  }

  printf("tinysnn-mnist-flash: accuracy=%u/%u mismatches=%u\n",
         correct,
         header.sample_count,
         mismatches);
  if (mismatch_prints > TINYSNN_MNIST_MAX_MISMATCH_PRINTS) {
    printf("tinysnn-mnist-flash: mismatch logs truncated after %u samples\n",
           TINYSNN_MNIST_MAX_MISMATCH_PRINTS);
  }
  return 0;
}
