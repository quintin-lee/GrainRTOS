#!/bin/bash
# Generate API documentation using Doxygen
# Usage: ./scripts/gen_docs.sh [clean]

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

cd "$PROJECT_DIR"

if [ "$1" = "clean" ]; then
    echo "Cleaning documentation..."
    rm -rf docs/api
fi

# Check if Doxygen is installed
if ! command -v doxygen &> /dev/null; then
    echo "Error: Doxygen is not installed."
    echo "Install with: sudo apt-get install doxygen graphviz"
    echo "            brew install doxygen graphviz (macOS)"
    exit 1
fi

echo "Generating API documentation..."
doxygen Doxyfile

echo ""
echo "Documentation generated successfully!"
echo "Open docs/api/html/index.html to view."
echo ""

# Try to open in browser
if command -v xdg-open &> /dev/null; then
    xdg-open docs/api/html/index.html &
elif command -v open &> /dev/null; then
    open docs/api/html/index.html &
fi
