#!/bin/bash

# This script runs the entire docker-compose process 10 times 
# with different parameters for benchmarking.

# Exit immediately if any command fails
set -e

# Create results directory if it doesn't exist
mkdir -p results

echo "--- STARTING 8 TEST RUNS ---"

# Loop from 1 to 10
for i in $(seq 1 8); do
    
    # 1. Set parameters for this run
    case $i in
        1) M=3;   N=3;   K=3;   Q=1   ;;
        2) M=3;   N=3;   K=3;   Q=3   ;;
        3) M=3;   N=3;  K=3;   Q=10   ;;
        4) M=3;   N=3; K=3;   Q=20   ;;
        5) M=3;   N=3; K=3;   Q=30   ;;
        6) M=3;   N=5; K=3;  Q=10   ;;
        7) M=3;   N=10; K=3; Q=10   ;;
        8) M=5;   N=5; K=5; Q=10   ;;
    esac

    echo ""
    echo "=========================================================="
    echo "--- TEST $i/8: m=$M, n=$N, k=$K, q=$Q ---"
    echo "=========================================================="
    echo ""

    # 2. Export variables for docker-compose to use
    export M N K Q

    # 3. Run the Docker containers
    # --build: Rebuilds image (good if code changed)
    # --force-recreate: Ensures fresh containers
    docker-compose up --build --force-recreate

    # 4. Construct the expected CSV filename
    CSV_FILE="results/data_${M}_${N}_${K}_${Q}.csv"

    # 5. Run plotting script on the host
    echo "Docker finished for Test $i. Plotting results..."
    
    if [ -f "$CSV_FILE" ]; then
        echo "Found data file: $CSV_FILE"
        # Use python3 just in case 'python' isn't linked
        python plot.py "$CSV_FILE"
    else
        echo "Error: Expected data file $CSV_FILE was not found. Skipping plot for this run."
    fi
    
    echo ""
    echo "--- TEST $i/8 COMPLETE ---"
    echo ""

done

echo "=========================================================="
echo "--- ALL 8 TESTS COMPLETE ---"
echo "Check the 'results' folder for your CSV and PNG files."
echo "=========================================================="