#!/usr/bin/env python3
import hashlib, hmac

pw = b"dataserv2024"
salt = b""
rands = b"z8kQzi41PG"

stored = "65cbbb33cabd4041df38f1709056b138b160fc6bb37a0dec7884d35d6f3169439128c27e20f6905c9a2ee9118f6c97b859c6"
print(f"Stored hash length: {len(stored)} chars = {len(stored)//2} bytes")
print()

# sha256 variants
tests = [
    ("sha256(pw)",                   hashlib.sha256(pw).hexdigest()),
    ("sha256(pw+salt)",              hashlib.sha256(pw+salt).hexdigest()),
    ("sha256(pw+rands)",             hashlib.sha256(pw+rands).hexdigest()),
    ("sha512(pw)",                   hashlib.sha512(pw).hexdigest()),
    ("sha512(pw+salt)",              hashlib.sha512(pw+salt).hexdigest()),
    ("sha512(pw+rands)",             hashlib.sha512(pw+rands).hexdigest()),
    ("sha384(pw)",                   hashlib.sha384(pw).hexdigest()),
    ("sha384(pw+rands)",             hashlib.sha384(pw+rands).hexdigest()),
    # PBKDF2 with various params
    ("pbkdf2_sha256(pw,salt,1000,32)", hashlib.pbkdf2_hmac('sha256', pw, salt, 1000, 32).hex()),
    ("pbkdf2_sha256(pw,rands,10000,32)", hashlib.pbkdf2_hmac('sha256', pw, rands, 10000, 32).hex()),
]

for name, h in tests:
    match = "MATCH!" if h == stored else ("PREFIX" if stored.startswith(h[:16]) else "")
    print(f"{name:45s} len={len(h):3d}  {match}")
    if match:
        print(f"  -> {h}")

print()
print(f"Stored: {stored}")
