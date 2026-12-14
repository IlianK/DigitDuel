#!/bin/sh
# Downloads the MNIST digits (about 11.6 MB) into data/. Only needed for training.
set -e
cd "$(dirname "$0")/.."
mkdir -p data
for name in train-images-idx3-ubyte train-labels-idx1-ubyte t10k-images-idx3-ubyte t10k-labels-idx1-ubyte; do
    [ -f "data/$name" ] && continue
    curl -fL --output "data/$name.gz" "https://storage.googleapis.com/cvdf-datasets/mnist/$name.gz"
    gunzip "data/$name.gz"
done
echo "The digits are in data/"
