# Development container with every tool that tests/run_all.sh and
# tests/run_static_analysis.sh can use, so that a contributor can run the same
# gates as CI without installing anything on the host:
#
#   docker build -t strictnum-dev -f .devcontainer/Dockerfile .
#   docker run --rm -v "$PWD":/work -w /work strictnum-dev sh tests/run_all.sh
#
# 32-bit execution (gcc-multilib) and qemu-user (big-endian runs) are included,
# so the checks that are "delegated to CI" on a laptop run here too. Mirrors the
# package list of the CI jobs; see .github/workflows/ci.yml.
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl git make pkg-config python3 python3-pip python3-venv \
        gcc g++ gcc-multilib g++-multilib libc6-dev-i386 \
        clang clang-tidy libclang-rt-18-dev \
        cppcheck shellcheck tcc gdb \
        cmake meson ninja-build gcovr \
        qemu-user qemu-user-static \
        gcc-aarch64-linux-gnu gcc-arm-none-eabi gcc-avr avr-libc \
    && rm -rf /var/lib/apt/lists/*

# Matches the repository's own conventions: LF endings, no root-owned build output.
RUN useradd -m dev
USER dev
WORKDIR /work
ENV STRICT_SKIPS=0
CMD ["sh", "tests/run_all.sh"]
