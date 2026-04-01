#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "tinysnn/iris_cerebras_artifact.h"
#include "tinysnn/tinysnn.h"
#include "tinysnn_smoke_data.h"

static int print_result(
    SNN *snn,
    const char *name,
    uint8_t reference_prediction,
    uint8_t dataset_label) {
  int predicted = rate_decode_classify(snn);
  uint32_t output_size = snn->cerebras_artifact->output_size;
  uint32_t i;

  printf(
      "%s: predicted=%d reference=%u dataset=%u counts=[",
      name,
      predicted,
      reference_prediction,
      dataset_label);
  for (i = 0; i < output_size; ++i) {
    printf("%s%u", i == 0 ? "" : ",", snn->last_output_counts[i]);
  }
  printf("]\n");

  return (predicted == (int)reference_prediction) ? 0 : 4;
}

int main(void) {
  fp_t input[4];
  SNN *snn;
  int rc;
  unsigned i;

  for (i = 0; i < 4; ++i) {
    input[i] = (fp_t)kTinySnnIrisSmokeInput[i];
  }

  srand(1);
  snn = init_snn(4u, 50u, RATE, RATE);
  if (snn == NULL) {
    printf("tinysnn-iris: init_snn failed\n");
    return 1;
  }

  if (add_layer(snn, 64u, LIF, FP(+1, 0, 75, 2), NULL, NULL) == NULL ||
      add_layer(snn, 3u, LIF, FP(+1, 0, 75, 2), NULL, NULL) == NULL) {
    printf("tinysnn-iris: add_layer failed\n");
    return 2;
  }

  rc = tinysnn_bind_cerebras(snn, &kTinySnnIrisCerebrasArtifact);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-iris: bind failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 3;
  }

  rc = tinysnn_program_cerebras(snn);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-iris: program failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 5;
  }

  poisson_rate_encode(snn, input);
  rc = tinysnn_infer(snn);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-iris: infer failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 6;
  }

  return print_result(
      snn,
      "tinysnn-iris",
      kTinySnnIrisSmokeReferencePrediction,
      kTinySnnIrisSmokeDatasetLabel);
}
