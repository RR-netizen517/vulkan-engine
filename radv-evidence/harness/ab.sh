#!/bin/bash
# ab.sh <variant> <rounds> <tag>...: interleaved A/B timing, one compile at a time
cd "$(dirname "$0")"; v=$1; n=$2; shift 2
for r in $(seq $n); do for t in "$@"; do python3 run.py $t ../spv/$t ../results.csv 1 $v; done; done
