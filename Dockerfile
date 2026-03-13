FROM ubuntu:noble-20260210.1

ARG BUILD_PROFILE=Release
ARG TSAN=ON

RUN <<EOF
apt-get update -y
apt-get install build-essential -y
apt-get install cmake -y
apt-get install libgtest-dev -y
EOF

COPY . /concurrency

CMD mkdir build

RUN cmake -B ./build -S ./concurrency -DCMAKE_BUILD_TYPE=$BUILD_PROFILE -DENABLE_TSAN=$TSAN

RUN make -C ./build

