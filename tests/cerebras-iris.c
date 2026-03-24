#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "cerebras_iris_data.h"
#include "rocc.h"

static const cerebras_cmd128_t kCerebrasPollCmd = {
    0x2000000000000000ULL,
    0x0000000000000001ULL,
};

static unsigned g_sample_index;

static inline uint64_t cerebras_rocc(uint64_t hi, uint64_t lo) {
  uint64_t resp;
  ROCC_INSTRUCTION_DSS(0, resp, hi, lo, 1);
  return resp;
}

static int cerebras_harvest_response(uint64_t resp, uint32_t counts[3], int *done) {
  static const unsigned shifts[5] = {53, 42, 31, 20, 9};
  unsigned packet_count = (unsigned)((resp >> 1) & 0x7u);
  unsigned i;

  *done = (int)(resp & 0x1u);
  if (packet_count > 5) {
    return 10;
  }

  for (i = 0; i < packet_count; ++i) {
    unsigned cls = (unsigned)((resp >> shifts[i]) & 0x1Fu);
    if (cls > 2) {
      return 11;
    }
    counts[cls] += 1;
  }

  return 0;
}

static int cerebras_poll_until_done(const char *phase, uint32_t counts[3]) {
  unsigned attempt;

  for (attempt = 0; attempt < 4096; ++attempt) {
    uint64_t resp = cerebras_rocc(kCerebrasPollCmd.hi, kCerebrasPollCmd.lo);
    int done = 0;
    int err = cerebras_harvest_response(resp, counts, &done);
    if (err) {
      printf("cerebras-iris: %s poll error attempt=%u rc=%d resp=0x%016" PRIx64 "\n",
             phase,
             attempt + 1,
             err,
             resp);
      return err;
    }
    if (done) {
      return 0;
    }
  }

  printf("cerebras-iris: %s poll timeout counts=[%u,%u,%u]\n",
         phase,
         counts[0],
         counts[1],
         counts[2]);
  return 12;
}

static int cerebras_tail_drain(uint32_t counts[3]) {
  unsigned outer;
  int done = 0;
  int err = 0;

  for (outer = 0; outer < 2; ++outer) {
    uint64_t resp = cerebras_rocc(kCerebrasPollCmd.hi, kCerebrasPollCmd.lo);
    err = cerebras_harvest_response(resp, counts, &done);
    if (err) {
      printf("cerebras-iris: tail-seed error rc=%d resp=0x%016" PRIx64 "\n",
             err,
             resp);
      return err;
    }
  }

  for (outer = 0; !done && outer < 4096; ++outer) {
    err = cerebras_poll_until_done("tail-wait", counts);
    if (err) {
      return err;
    }

    for (unsigned i = 0; i < 2; ++i) {
      uint64_t resp = cerebras_rocc(kCerebrasPollCmd.hi, kCerebrasPollCmd.lo);
      err = cerebras_harvest_response(resp, counts, &done);
      if (err) {
        printf("cerebras-iris: tail-refill error rc=%d resp=0x%016" PRIx64 "\n",
               err,
               resp);
        return err;
      }
    }
  }

  if (!done) {
    printf("cerebras-iris: sample %u tail-drain timeout counts=[%u,%u,%u]\n",
           g_sample_index + 1,
           counts[0],
           counts[1],
           counts[2]);
    return 13;
  }
  return 0;
}

static int cerebras_run_sample(const cerebras_sample_span_t *sample, uint8_t expected) {
  uint32_t counts[3] = {0, 0, 0};
  unsigned i;
  uint8_t predicted = 0;
  int err;

  for (i = 0; i < sample->count; ++i) {
    const cerebras_cmd128_t *cmd = &kCerebrasIrisSpikeCmds[sample->start + i];
    const unsigned is_end_of_timestep = (unsigned)(cmd->lo & 0x1u);
    unsigned step = i + 1;
    uint64_t resp;
    int done = 0;

    resp = cerebras_rocc(cmd->hi, cmd->lo);
    err = cerebras_harvest_response(resp, counts, &done);
    if (err) {
      printf("cerebras-iris: sample %u command error step=%u rc=%d resp=0x%016" PRIx64 "\n",
             g_sample_index + 1,
             step,
             err,
             resp);
      return err;
    }

    if (is_end_of_timestep && !done) {
      err = cerebras_poll_until_done("timestep-poll", counts);
      if (err) {
        return err;
      }
    }
  }

  err = cerebras_tail_drain(counts);
  if (err) {
    return err;
  }

  if ((counts[0] + counts[1] + counts[2]) == 0) {
    return 14;
  }

  for (i = 1; i < 3; ++i) {
    if (counts[i] > counts[predicted]) {
      predicted = (uint8_t)i;
    }
  }

  printf(
      "sample %u expected=%u predicted=%u counts=[%u,%u,%u]\n",
      g_sample_index + 1,
      expected,
      predicted,
      counts[0],
      counts[1],
      counts[2]);

  if (predicted != expected) {
    return 15;
  }

  return 0;
}

int main(void) {
  unsigned i;

  for (i = 0; i < kCerebrasIrisInitCount; ++i) {
    (void)cerebras_rocc(kCerebrasIrisInit[i].hi, kCerebrasIrisInit[i].lo);
  }

  for (i = 0; i < kCerebrasIrisSampleCount; ++i) {
    int rc;

    g_sample_index = i;
    rc = cerebras_run_sample(&kCerebrasIrisSamples[i], kCerebrasIrisExpected[i]);
    if (rc != 0) {
      printf("cerebras-iris: failure sample=%u rc=%d\n", i + 1, rc);
      return rc;
    }
  }

  printf("cerebras-iris: PASS (%u/%u)\n",
         (unsigned)kCerebrasIrisSampleCount,
         (unsigned)kCerebrasIrisSampleCount);
  return 0;
}
