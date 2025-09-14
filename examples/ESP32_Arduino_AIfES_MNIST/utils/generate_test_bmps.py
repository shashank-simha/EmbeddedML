#!/usr/bin/env python3
import numpy as np
from torchvision import datasets
import os

# Config
NUM_SAMPLES = 10  # Number of test images to save as BMP
OUTPUT_DIR = "mnist_bmps"

os.makedirs(OUTPUT_DIR, exist_ok=True)

def create_grayscale_bmp(image_data, label):
    """
    Create 8-bit grayscale BMP from 28x28 uint8 numpy array (top-down).
    Includes 256-color grayscale palette for viewer compatibility, bottom-up for standard BMP.
    """
    height, width = image_data.shape
    # Flip to bottom-up for BMP
    image_data = np.flipud(image_data)
    # Pixel data (row-major, pad to 4-byte boundary)
    row_size = ((width + 3) // 4) * 4
    pixel_data = b''
    for y in range(height):
        row = image_data[y, :].tobytes()
        pixel_data += row + b'\x00' * (row_size - width)  # Pad row
    # Grayscale palette: 256 entries (R=G=B=index, A=0)
    palette = b''.join(bytes([i, i, i, 0]) for i in range(256))
    # File size (14-byte BMP header + 40-byte DIB header + 1024-byte palette + pixel data)
    file_size = 14 + 40 + len(palette) + len(pixel_data)
    # BMP header (14 bytes)
    bmp_header = b'BM' + file_size.to_bytes(4, 'little') + b'\x00\x00\x00\x00' + (14 + 40 + len(palette)).to_bytes(4, 'little')
    # DIB header (40 bytes)
    dib_header = (
        (40).to_bytes(4, 'little') +  # biSize
        width.to_bytes(4, 'little') + height.to_bytes(4, 'little') +  # width, height
        (1).to_bytes(2, 'little') + (8).to_bytes(2, 'little') +  # planes, bpp
        (0).to_bytes(4, 'little') +  # biCompression (BI_RGB)
        (row_size * height).to_bytes(4, 'little') +  # biSizeImage
        (0).to_bytes(4, 'little') * 2 +  # biXPelsPerMeter, biYPelsPerMeter
        (256).to_bytes(4, 'little') +  # biClrUsed
        (0).to_bytes(4, 'little')  # biClrImportant
    )
    # Combine
    bmp = bmp_header + dib_header + palette + pixel_data
    # Save
    file_path = os.path.join(OUTPUT_DIR, f"mnist_test_{label}_{np.random.randint(10000)}.bmp")
    with open(file_path, 'wb') as f:
        f.write(bmp)
    print(f"Saved {file_path} ({file_size} bytes)")

# Load MNIST test set
test = datasets.MNIST(root="data", train=False, download=True)

# Save NUM_SAMPLES random images as BMP
indices = np.random.choice(len(test), NUM_SAMPLES, replace=False)
for idx in indices:
    img = test.data[idx].numpy()  # 28x28 uint8
    label = test.targets[idx].item()
    create_grayscale_bmp(img, label)

print(f"All BMPs saved in {OUTPUT_DIR}/")
