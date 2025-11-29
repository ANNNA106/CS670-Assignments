#!/bin/bash

# Create results directory
mkdir -p results

# Prompt input
read -p "Enter the number of users (m): " M
read -p "Enter the number of items (n): " N
read -p "Enter the number of features (k): " K
read -p "Enter the number of queries (q): " Q

export M N K Q

echo "Starting MPC protocol..."
# Run Docker
docker-compose up --build --force-recreate

# Construct the expected CSV filename based on inputs
CSV_FILE="results/data_${M}_${N}_${K}_${Q}.csv"

echo ""
echo "Docker finished."

if [ -f "$CSV_FILE" ]; then
    echo "Found data file: $CSV_FILE"
    echo "Running Plotting Script..."
    python plot.py "$CSV_FILE"
else
    echo "Error: Expected data file $CSV_FILE was not found."
fi