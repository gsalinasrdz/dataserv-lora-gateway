#!/usr/bin/env python3
import hashlib

pw = b"dataserv2024"
salt = b"eUXQOnqSZA"
stored = "045a9a3df5a7b62bb1d1c156f3fd2d825e33004bb37f25105c2cc0382ebfbb5441d01fa6b02ec1fd8475e533b44d05ba98c6"

print("Stored: " + stored)
print("Length: " + str(len(stored)) + " chars = " + str(len(stored)//2) + " bytes")
print()

tests = [
    ("sha256(pw+salt)",   hashlib.sha256(pw + salt).hexdigest()),
    ("sha256(salt+pw)",   hashlib.sha256(salt + pw).hexdigest()),
    ("sha512(pw+salt)",   hashlib.sha512(pw + salt).hexdigest()),
    ("sha384(pw+salt)",   hashlib.sha384(pw + salt).hexdigest()),
    ("sha256(pw)",        hashlib.sha256(pw).hexdigest()),
    ("sha512(pw)",        hashlib.sha512(pw).hexdigest()),
]

for iters in [1, 10, 100, 1000, 5000, 10000, 50000]:
    for length in [40, 48, 50, 52]:
        h = hashlib.pbkdf2_hmac('sha256', pw, salt, iters, length).hex()
        tests.append(("pbkdf2(pw,salt," + str(iters) + "," + str(length) + ")", h))
    h2 = hashlib.pbkdf2_hmac('sha256', pw, b"", iters, 50).hex()
    tests.append(("pbkdf2(pw,nosalt," + str(iters) + ",50)", h2))

for name, h in tests:
    mark = "MATCH! " if h == stored else ("PREFIX " if stored.startswith(h[:20]) else "")
    if mark:
        print(mark + name + " -> " + h)

print()
print("sha256 result (64 hex):")
print(hashlib.sha256(pw + salt).hexdigest())
print()
print("First 20 chars of stored: " + stored[:20])
