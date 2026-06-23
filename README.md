# czip - Simple File Compression Utility in Pure C

[![C Standard](https://img.shields.io/badge/C-C99%20%2F%20C11-blue.svg)](https://en.wikipedia.org/wiki/C11_(C_standard_revision))
[![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg)]()
[![License](https://img.shields.io/badge/license-MIT-green.svg)]()

**czip** is a command-line file compression utility written in pure C with no external dependencies. It implements two popular compression algorithms, **Run-Length Encoding (RLE)** and **Huffman Coding**, in a transparent and efficient way.

This project is designed as an intermediate-to-advanced educational reference for understanding bit manipulation, low-level memory management, and tree and min-heap data structures in a practical, real-world program.

---

## Key Features

* **Two Lossless Compression Algorithms:**
    * **RLE (PackBits Variant):** Highly effective for data with many consecutive repeated values, such as bitmaps or sensor logs. It avoids size inflation on random data.
    * **Huffman Coding:** Well-suited for natural-language text files, reducing size by up to $\ge 30\%$.
* **Automatic Detection (`-a auto`):** Analyzes Shannon entropy and run patterns in the first 4 KB of the file to automatically choose the best algorithm.
* **Integrity Verification (CRC32):** Ensures decompressed output is 100% bit-for-bit identical to the original file and helps prevent silent data corruption.
* **Batch Processing:** Supports compressing and decompressing multiple files at once using glob patterns, such as `*.txt`.
* **Lightweight and Fast:** Written in pure C, producing a binary smaller than $< 200 \text{ KB}$ with compression throughput up to $50 \text{ MB/s}$ for RLE and $20 \text{ MB/s}$ for Huffman.

---

## Directory Structure

```text
kompresi-file-sederhana/
|-- src/                # Main source code (.c and .h)
|-- tests/              # Unit tests using the Unity Framework and sample files
|-- docs/               # In-depth algorithm documentation and format specification
|-- Makefile            # Cross-platform build automation script
`-- README.md
```
