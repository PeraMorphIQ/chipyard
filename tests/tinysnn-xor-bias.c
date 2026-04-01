#include <stdio.h>

#include "tinysnn/tinysnn.h"

static const uint32_t kTinySnnXorDummyLayerSizes[2] = {4u, 2u};
static const tinysnn_cerebras_node_t kTinySnnXorDummyPlacement[6] = {
    {0u, 0u}, {0u, 1u}, {0u, 2u}, {0u, 3u}, {1u, 0u}, {1u, 1u},
};
static const uint16_t kTinySnnXorDummyInputPackets[2] = {0x400u, 0x401u};
static const uint16_t kTinySnnXorDummyOutputPackets[2] = {0x000u, 0x001u};
static const tinysnn_cerebras_cmd128_t kTinySnnXorDummyInit[1] = {
    {0x1000000000000000ULL, 0x0000000000000000ULL},
};
static const tinysnn_cerebras_artifact_t kTinySnnXorDummyArtifact = {
    "xor-dummy",
    2u,
    2u,
    2u,
    10u,
    kTinySnnXorDummyLayerSizes,
    kTinySnnXorDummyPlacement,
    6u,
    kTinySnnXorDummyInputPackets,
    kTinySnnXorDummyOutputPackets,
    2u,
    2u,
    kTinySnnXorDummyInit,
    1u,
};

int main(void) {
  fp_t bias1[4] = {0, 0, 0, 0};
  fp_t bias2[2] = {0, 0};
  SNN *snn = init_snn(2u, 10u, RATE, RATE);
  int rc;

  if (snn == NULL) {
    printf("tinysnn-xor-bias: init_snn failed\n");
    return 1;
  }

  if (add_layer(snn, 4u, LIF, FP(+1, 0, 50, 2), NULL, bias1) == NULL ||
      add_layer(snn, 2u, LIF, FP(+1, 0, 50, 2), NULL, bias2) == NULL) {
    printf("tinysnn-xor-bias: add_layer failed\n");
    return 2;
  }

  rc = tinysnn_bind_cerebras(snn, &kTinySnnXorDummyArtifact);
  printf("tinysnn-xor-bias: rc=%d (%s)\n", rc, tinysnn_strerror(rc));
  return (rc == TINYSNN_ERR_UNSUPPORTED_BIAS) ? 0 : 3;
}
