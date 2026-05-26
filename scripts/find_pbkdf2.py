#!/usr/bin/env python3
import hashlib

pw = b"dataserv2024"
rands = b"z8kQzi41PG"
stored = "65cbbb33cabd4041df38f1709056b138b160fc6bb37a0dec7884d35d6f3169439128c27e20f6905c9a2ee9118f6c97b859c6"

print("Testing PBKDF2-SHA256 with rands as salt, various iterations and lengths:")
for iters in [1, 100, 1000, 10000, 100000]:
    for length in [32, 48, 50, 64]:
        h = hashlib.pbkdf2_hmac('sha256', pw, rands, iters, length).hex()
        if h == stored:
            print(f"  MATCH! iters={iters} len={length}")
        elif h[:8] == stored[:8]:
            print(f"  PREFIX match: iters={iters} len={length}: {h[:16]}...")

print()
# Also check SHA256 with rands as hex salt
rands2_hex = rands.hex()
h2 = hashlib.sha256(pw + rands2_hex.encode()).hexdigest()
print(f"sha256(pw + hex(rands)) = {h2}")

# Check if it's sha256 twice
h3 = hashlib.sha256(hashlib.sha256(pw).digest() + rands).hexdigest()
print(f"sha256(sha256(pw) + rands) = {h3}")

# Grafana Go: hex(sha256(password + salt)) - where rands might be concatenated as well
import struct
h4 = hashlib.sha256(pw + rands).hexdigest()
print(f"sha256(pw+rands) = {h4}")

print(f"\nStored ({len(stored)} chars): {stored}")
