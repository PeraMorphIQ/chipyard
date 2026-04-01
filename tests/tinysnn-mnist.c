#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "tinysnn/mnist_cerebras_artifact.h"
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
  SNN *snn;
  fp_t input[784];
  int rc;
  unsigned i;

  srand(1);
  snn = init_snn(784u, 50u, RATE, RATE);
  if (snn == NULL) {
    printf("tinysnn-mnist: init_snn failed\n");
    return 1;
  }

  if (add_layer(snn, 64u, LIF, FP(+1, 0, 50, 2), NULL, NULL) == NULL ||
      add_layer(snn, 10u, LIF, FP(+1, 0, 50, 2), NULL, NULL) == NULL) {
    printf("tinysnn-mnist: add_layer failed\n");
    return 2;
  }

  rc = tinysnn_bind_cerebras(snn, &kTinySnnMnistCerebrasArtifact);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-mnist: bind failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 3;
  }

  rc = tinysnn_program_cerebras(snn);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-mnist: program failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 5;
  }
  printf("tinysnn-mnist: init packets programmed count=%u\n",
         kTinySnnMnistCerebrasArtifact.init_count);

  for (i = 0; i < 784u; ++i) {
    input[i] = FP_DIV(INT2FP(kTinySnnMnistSmokeInput[i]), INT2FP(255));
    input[i] = FP_DIV(
        FP_SUB(input[i], FP(+1, 0, 1307, 4)),
        FP(+1, 0, 3081, 4));
  }

  poisson_rate_encode(snn, input);
  rc = tinysnn_infer(snn);
  if (rc != TINYSNN_OK) {
    printf("tinysnn-mnist: infer failed rc=%d (%s)\n", rc, tinysnn_strerror(rc));
    return 6;
  }

  return print_result(
      snn,
      "tinysnn-mnist",
      kTinySnnMnistSmokeReferencePrediction,
      kTinySnnMnistSmokeDatasetLabel);
}
