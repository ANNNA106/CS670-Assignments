import pandas as pd
import matplotlib.pyplot as plt
import sys
import os

def parse_metadata(filepath):
    """Parses m, n, k, q from the first line of the file like # m=100,n=..."""
    metadata = {}
    try:
        with open(filepath, 'r') as f:
            first_line = f.readline().strip()
            if first_line.startswith("#"):
                parts = first_line[1:].split(',')
                for part in parts:
                    key, val = part.split('=')
                    metadata[key.strip()] = val.strip()
    except Exception as e:
        print(f"Error parsing metadata: {e}")
    return metadata

if __name__ == "__main__":
    # Accept filename from command line args
    if len(sys.argv) < 2:
        print("Usage: python3 plot.py <path_to_csv_file>")
        sys.exit(1)

    input_file = sys.argv[1]

    if not os.path.exists(input_file):
        print(f"Error: {input_file} not found.")
        sys.exit(1)

    df = pd.read_csv(input_file, comment='#')

    meta = parse_metadata(input_file)
    m = meta.get('m', 'unknown')
    n = meta.get('n', 'unknown')
    k = meta.get('k', 'unknown')
    q = meta.get('q', 'unknown')

    meta_str = f"Parameters: m={m}, n={n}, k={k}, q={q}"
    
    # Construct dynamic output filename in the same directory as input
    # e.g., results/data_100_...csv -> results/performance_plot_100_...png
    output_image = input_file.replace("data_", "performance_plot_").replace(".csv", ".png")

    plt.figure(figsize=(12, 7))
    
    plt.plot(df['query_index'], df['user_update_time_s'], 
             label='User Profile Update', color='blue', marker='o', markersize=4, alpha=0.7)
    
    plt.plot(df['query_index'], df['item_update_time_s'], 
             label='Item Profile Update', color='red', marker='s', markersize=4, alpha=0.7)

    plt.title("Profile Update Times per Query")
    plt.xlabel("Query Index")
    plt.ylabel("Time (seconds)")
    plt.legend()
    plt.grid(True, linestyle='--', alpha=0.6)

    # Add Metadata text beneath the plot
    plt.figtext(0.5, 0.01, meta_str, wrap=True, horizontalalignment='center', fontsize=12, bbox={"facecolor":"orange", "alpha":0.2, "pad":5})

    plt.subplots_adjust(bottom=0.15)

    plt.savefig(output_image)
    print(f"Plot saved to {output_image}")