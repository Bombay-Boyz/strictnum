# Template for google/oss-fuzz (see project.yaml in this directory).
FROM gcr.io/oss-fuzz-base/base-builder
RUN git clone --depth 1 https://github.com/Bombay-Boyz/strictnum $SRC/strictnum
WORKDIR $SRC/strictnum
COPY build.sh $SRC/
