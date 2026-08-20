#!/bin/bash
# Runs the 4 core pilot configurations (2 PQC schemes x 2 spreading factors)
# and appends each RESULT line to results.csv.
#
# Run from the ns-3.48 root directory after building (see setup steps).

set -e

echo "scheme,sf,fragments,wallClockCompletionSeconds" > results.csv

for scheme in "ML-KEM-512" "ML-KEM-1024"; do
  for sf in 7 12; do
    echo ">>> Running scheme=$scheme sf=$sf ..."
    output=$(./ns3 run "pqc-duty-cycle-pilot --scheme=$scheme --sf=$sf" 2>&1)
    echo "$output" | grep "^RESULT" | \
      sed "s/RESULT,fragments=/${scheme},${sf},/;s/,wallClockCompletionSeconds=/,/" >> results.csv
    echo "$output" | grep -v "^RESULT" # surface any warnings/errors inline
  done
done

echo ""
echo "Done. Results in results.csv:"
cat results.csv
