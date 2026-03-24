Frozen Iris verification artifacts for `tests/cerebras-iris.c`.

- `init_bytes.txt` is the committed CerebraS initialization byte stream for the Iris 4->16->3 LIF network.
- `spike_values.txt` contains 30 samples x 50 timesteps x 4 input slots in the raw format expected by `convert_spikes.py`.
- `labels.txt` is the expected class for each of the 30 samples.

These artifacts are consumed by `generators/cerebra-s/scripts/generate_iris_header.py`, which converts them into the committed `tests/cerebras_iris_data.h` header for bare-metal RoCC verification.
