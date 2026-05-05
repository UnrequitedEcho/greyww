FROM docker.io/library/debian:stable-slim

RUN apt-get update && apt-get install -y \
    build-essential \
    meson \
    pkg-config \
    libgtk-3-dev \
    libcairo2-dev \
    libglib2.0-dev \
    libwayland-dev \
    libjsoncpp-dev \
    libglibmm-2.4-dev \
    clangd \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /
