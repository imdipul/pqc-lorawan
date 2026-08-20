# PQC over LoRaWAN: Duty-Cycle-Correct Handshake Completion Time

Simulation code and dataset for measuring the true wall-clock completion time of post-quantum (ML-KEM) handshakes over LoRaWAN under real EU868 duty-cycle enforcement — extending the idealized, duty-cycle-naive fragmentation model of Sakk et al. (2026), *Future Internet*, [10.3390/fi18060316](https://doi.org/10.3390/fi18060316).

**Paper:** in preparation / submitted — link will be added here once available.

## Key finding

Under EU868's mandatory 1% duty cycle, real handshake completion time exceeds the idealized transmit-time estimate reported in prior work by **3–5 orders of magnitude** — minutes instead of milliseconds at SF7, hours instead of milliseconds at SF12 — with a consistent ratio across ML-KEM-512 and ML-KEM-1024, indicating the gap is driven systematically by duty-cycle-mandated silence rather than handshake size.

| Scheme | SF | Idealized (Sakk et al. 2026) | This work |
|---|---|---|---|
| ML-KEM-512 | 7 | 50.2 ms | 255.6 s (4.3 min) |
| ML-KEM-512 | 12 | 50.2 ms | 7,889.9 s (2.19 h) |
| ML-KEM-1024 | 7 | 100.4 ms | 510.3 s (8.5 min) |
| ML-KEM-1024 | 12 | 100.4 ms | 16,041.8 s (4.46 h) |

## Repository contents

- `pqc-lorawan-duty-cycle-pilot.cc` — ns-3 simulation script. Fragments a PQC handshake across LoRaWAN's real application-payload limits (51 B at SF12, 222 B at SF7) and drives it through the [signetlabdei/lorawan](https://github.com/signetlabdei/lorawan) module's native EU868 duty-cycle enforcement, measuring true wall-clock completion time.
- `run-pilot-sweep.sh` — runs all 4 configurations (2 PQC schemes × 2 spreading factors) and writes `results.csv`.
- `results.csv` — raw output from the sweep: scheme, spreading factor, fragment count, wall-clock completion time (seconds).

## Requirements

- [ns-3.48](https://github.com/nsnam/ns-3-dev-git) (branch `ns-3.48`)
- [signetlabdei/lorawan](https://github.com/signetlabdei/lorawan) module, placed at `src/lorawan` inside the ns-3.48 source tree
- Python 3, CMake, a C++ build toolchain (g++/clang)

## Reproducing the results

```bash
git clone --branch ns-3.48 https://github.com/nsnam/ns-3-dev-git.git ns-3.48
git clone https://github.com/signetlabdei/lorawan.git
cp -r lorawan ns-3.48/src/lorawan
cd ns-3.48
python3 ns3 configure --enable-examples --enable-modules="core,network,mobility,lorawan"
python3 ns3 build

cp /path/to/pqc-lorawan-duty-cycle-pilot.cc scratch/pqc-duty-cycle-pilot.cc
cp /path/to/run-pilot-sweep.sh .
chmod +x run-pilot-sweep.sh
./run-pilot-sweep.sh
```

Each configuration runs under an ideal channel (0% packet loss) to isolate the duty-cycle effect from packet-loss effects, so results are deterministic and exactly reproducible — no random seed involved.

## Handshake sizes used

Public-key + ciphertext totals, taken from Sakk et al. (2026), Table 3, and consistent with FIPS 203:

- ML-KEM-512: 800 B (public key) + 768 B (ciphertext) = **1,568 bytes**
- ML-KEM-1024: 1,568 B + 1,568 B = **3,136 bytes**

The resulting fragment counts (31/8 for ML-KEM-512, 62/15 for ML-KEM-1024, at SF12/SF7 respectively) independently match Sakk et al.'s own Table 10 exactly — an internal cross-validation between this simulation and their liboqs-based measurements.

## Limitations

Single end device–gateway link (no multi-device contention); ideal channel (stochastic packet loss left as future work); fixed data rate (ADR disabled); models the duty-cycle cost of one direction of the fragmented exchange rather than a full bidirectional round trip. See the paper's Discussion section for details.

## Citing this work

If you use this code or dataset, please cite:

```bibtex
@article{poudel2026pqclorawan,
  author  = {Poudel, Dipul},
  title   = {Beyond Idealized Fragmentation: Duty-Cycle-Limited Completion Time of Post-Quantum Handshakes over LoRaWAN},
  journal = {[venue, once accepted]},
  year    = {2026}
}
```

## License

MIT — see `LICENSE`. (If this file isn't in the repo yet: GitHub → **Add file → Create new file** → name it `LICENSE` → GitHub will offer to auto-fill an MIT template.)

## Contact

Dipul Poudel — School of Computer Science and Engineering, University of Sunderland, UK — bj28pe@student.sunderland.ac.uk
