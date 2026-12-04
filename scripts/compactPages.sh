#!/bin/bash

# Drop the page cache so every run starts with the ITCH file out of memory. Otherwise a build
# that doesn't fadvise leaves gigabytes of the file cached, and the next run starts short of
# free memory.
sync
echo 3 | sudo tee /proc/sys/vm/drop_caches
echo 1 | sudo tee /proc/sys/vm/compact_memory
