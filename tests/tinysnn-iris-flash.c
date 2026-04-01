#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "mmio.h"
#include "spiflash.h"
#include "tinysnn/iris_cerebras_artifact.h"
#include "tinysnn/tinysnn.h"
#include "tinysnn_iris_flash.h"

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

static int tinysnn_validate_flash_header(const tinysnn_iris_flash_header_t *header) {
  if (header->magic != TINYSNN_IRIS_FLASH_MAGIC) {
    printf("tinysnn-iris-flash: bad magic 0x%08x\n", header->magic);
    return 1;
  }
  if (header->version != TINYSNN_IRIS_FLASH_VERSION) {
    printf("tinysnn-iris-flash: unsupported version %u\n", header->version);
    return 2;
  }
  if (header->input_dim != TINYSNN_IRIS_FLASH_INPUT_DIM) {
    printf("tinysnn-iris-flash: bad input_dim %u\n", header->input_dim);
    return 3;
  }
  if (header->record_bytes != sizeof(tinysnn_iris_flash_record_t)) {
    printf("tinysnn-iris-flash: bad record size %u\n", header->record_bytes);
    return 4;
  }
  if (header->label_encoding != TINYSNN_IRIS_LABEL_ENCODING_SPECIES) {
    printf("tinysnn-iris-flash: bad label encoding %u\n", header->label_encoding);
    return 5;
  }
  if (header->sample_count == 0u) {
    printf("tinysnn-iris-flash: dataset is empty\n");
    return 6;
  }
  return 0;
}

static int tinysnn_scan_feature_maxima(
    volatile const tinysnn_iris_flash_record_t *records,
    uint32_t sample_count,
    fp_t maxima[TINYSNN_IRIS_FLASH_INPUT_DIM]) {
  uint32_t sample_idx;
  uint32_t feature_idx;

  for (feature_idx = 0; feature_idx < TINYSNN_IRIS_FLASH_INPUT_DIM; ++feature_idx) {
    maxima[feature_idx] = FP(+1, 0, 0, 1);
  }

  for (sample_idx = 0; sample_idx < sample_count; ++sample_idx) {
    for (feature_idx = 0; feature_idx < TINYSNN_IRIS_FLASH_INPUT_DIM; ++feature_idx) {
      fp_t value = (fp_t)records[sample_idx].input[feature_idx];
      if (value > maxima[feature_idx]) {
        maxima[feature_idx] = value;
      }
    }
  }

  for (feature_idx = 0; feature_idx < TINYSNN_IRIS_FLASH_INPUT_DIM; ++feature_idx) {
    if (maxima[feature_idx] <= 0) {
      return 1;
    }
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
  uintptr_t flash_base = SPIFLASH_BASE_MEM + TINYSNN_IRIS_FLASH_OFFSET;
  volatile const tinysnn_iris_flash_header_t *flash_header =
      (volatile const tinysnn_iris_flash_header_t *)flash_base;
  volatile const tinysnn_iris_flash_record_t *flash_records =
      (volatile const tinysnn_iris_flash_record_t *)(flash_base + sizeof(tinysnn_iris_flash_header_t));
  tinysnn_iris_flash_header_t header;
  fp_t feature_max[TINYSNN_IRIS_FLASH_INPUT_DIM];
  SNN *snn;
  uint32_t correct = 0;
  uint32_t mismatches = 0;
  uint32_t sample_idx;
  int rc;

  tinysnn_configure_default_spiflash();
  header = *flash_header;
  rc = tinysnn_validate_flash_header(&header);
  if (rc != 0) {
    return 1;
  }
  if (tinysnn_scan_feature_maxima(flash_records, header.sample_count, feature_max) != 0) {
    printf("tinysnn-iris-flash: failed to compute feature maxima\n");
    return 12;
  }

  srand(1);
  snn = init_snn(TINYSNN_IRIS_FLASH_INPUT_DIM, 50u, RATE, RATE);
  if (snn == NULL) {
    printf("tinysnn-iris-flash: init_snn failed\n");
    return 7;
  }

  if (add_layer(snn, 64u, LIF, FP(+1, 0, 75, 2), NULL, NULL) == NULL ||
      add_layer(snn, 3u, LIF, FP(+1, 0, 75, 2), NULL, NULL) == NULL) {
    printf("tinysnn-iris-flash: add_layer failed\n");
    return 8;
  }

  rc = tinysnn_bind_cerebras(snn, &kTinySnnIrisCerebrasArtifact);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-iris-flash: bind failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 9;
  }

  rc = tinysnn_program_cerebras(snn);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-iris-flash: program failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 10;
  }

  printf("tinysnn-iris-flash: loaded %u samples from flash offset 0x%08lx\n",
         header.sample_count,
         (unsigned long)TINYSNN_IRIS_FLASH_OFFSET);
  printf("tinysnn-iris-flash: feature_max=[%d,%d,%d,%d]\n",
         feature_max[0],
         feature_max[1],
         feature_max[2],
         feature_max[3]);

  for (sample_idx = 0; sample_idx < header.sample_count; ++sample_idx) {
    volatile const tinysnn_iris_flash_record_t *record = &flash_records[sample_idx];
    fp_t input[TINYSNN_IRIS_FLASH_INPUT_DIM];
    uint8_t label = (uint8_t)record->label;
    int predicted;
    uint32_t j;

    reset_network(snn);
    for (j = 0; j < TINYSNN_IRIS_FLASH_INPUT_DIM; ++j) {
      input[j] = FP_DIV((fp_t)record->input[j], feature_max[j]);
    }

    poisson_rate_encode(snn, input);
    rc = tinysnn_infer(snn);
    if (rc != TINYSNN_OK) {
      printf("tinysnn-iris-flash: infer failed at sample %u rc=%d (%s)\n",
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
      printf("tinysnn-iris-flash: sample=%u predicted=%d label=%u",
             sample_idx,
             predicted,
             label);
      tinysnn_print_counts(snn);
      printf("\n");
    }
  }

  printf("tinysnn-iris-flash: accuracy=%u/%u mismatches=%u\n",
         correct,
         header.sample_count,
         mismatches);
  return 0;
}
