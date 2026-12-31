# -----------------------------------------------------------------------------
# A universal MinGW-w64 + Qt5 cross-compile toolchain image (MXE, shared target).
#
# It is project-agnostic: it contains only the cross toolchain (GCC/MinGW-w64,
# CMake, Qt5, libxml2, pcre2) plus wine64 for running the cross-built tests. It
# bakes in NO project and NO build script; a project mounts its sources and runs
# its own cross-build script inside this image (see packaging/build-windows-docker.sh).
#
# Build (one time, ~1-2 h to compile MXE, then cached):
#   docker build -t mxe-mingw-qt5 packaging/windows-docker
#
# Reusable for any MinGW/Qt5 project, not just Cyberiada.
# -----------------------------------------------------------------------------
FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive

# MXE build prerequisites on Ubuntu (see https://mxe.cc/#requirements),
# plus wine64 (run the cross-built tests) and zip (assemble the packages)
RUN apt-get update && apt-get install -y --no-install-recommends \
        autoconf automake autopoint bash bison bzip2 cmake flex g++ g++-multilib \
        gettext git gperf intltool libc6-dev-i386 libgdk-pixbuf2.0-dev \
        libltdl-dev libgl-dev libssl-dev libtool-bin libxml-parser-perl \
        lzip make openssl p7zip-full patch perl python3 python3-mako \
        python3-yaml python3-pkg-resources python-is-python3 ruby sed unzip \
        wget xz-utils ca-certificates \
        wine wine64 zip \
    && rm -rf /var/lib/apt/lists/*

# pin MXE to a vetted snapshot for a reproducible toolchain (override with
# --build-arg MXE_REF=<ref>). MXE master is a moving target: recent commits
# relocated the cross tools under a build-triplet bin dir (breaking the generated
# cmake toolchain's compiler path) and pulled a mesa needing extra host deps. The
# build-YYYY-MM-DD tags are MXE's own tested states (Qt 5.15, gcc 11 — ample for a
# Qt5/C++17 cross build).
ARG MXE_REF=build-2022-04-09
ARG MXE_TARGET=x86_64-w64-mingw32.shared

# clone and build only the generic toolchain we need; drop the downloaded
# tarballs afterwards to keep the image smaller. qttools gives the cross lrelease
# that the editor's find_package(Qt5LinguistTools REQUIRED) needs to compile its
# .ts; qttranslations installs qtbase_<lang>.qm into qt5/translations so the
# editor embeds the Qt dialog catalogue (found via the cross qmake query)
RUN git clone https://github.com/mxe/mxe.git /opt/mxe \
    && cd /opt/mxe \
    && git checkout "${MXE_REF}" \
    && make MXE_TARGETS="${MXE_TARGET}" -j"$(nproc)" JOBS=1 \
        cc cmake qtbase qtsvg qttools qttranslations libxml2 pcre2 \
    && rm -rf /opt/mxe/pkg /opt/mxe/.ccache /opt/mxe/log

# the snapshot has OpenSSL 3.0.2, not supported since September 2026: the LTS 3.5 in its place. The
# interface of 3.x is kept, so the Qt built above takes it; a layer of its own, so an image built before
# gets it without the compile of MXE
ARG OPENSSL_VERSION=3.5.10
ARG OPENSSL_SHA256=809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
RUN cd /opt/mxe \
    && sed -i \
        -e "s|^\(\$(PKG)_VERSION *:=\).*|\1 ${OPENSSL_VERSION}|" \
        -e "s|^\(\$(PKG)_CHECKSUM *:=\).*|\1 ${OPENSSL_SHA256}|" \
        -e "s|^\(\$(PKG)_URL *:=\).*|\1 https://github.com/openssl/openssl/releases/download/openssl-${OPENSSL_VERSION}/openssl-${OPENSSL_VERSION}.tar.gz|" \
        src/openssl.mk \
    && make MXE_TARGETS="${MXE_TARGET}" JOBS="$(nproc)" openssl \
    && mkdir -p "usr/${MXE_TARGET}/share/licenses/openssl" \
    && tar -xOf "pkg/openssl-${OPENSSL_VERSION}.tar.gz" "openssl-${OPENSSL_VERSION}/LICENSE.txt" \
        > "usr/${MXE_TARGET}/share/licenses/openssl/LICENSE.txt" \
    && rm -rf /opt/mxe/pkg /opt/mxe/.ccache /opt/mxe/log

# the MXE cross tools (x86_64-w64-mingw32.shared-cmake, -gcc, ...) and wine
ENV PATH="/opt/mxe/usr/bin:${PATH}"
ENV MXE_TARGET="${MXE_TARGET}"
ENV MXE_PREFIX="/opt/mxe/usr/${MXE_TARGET}"

# no ENTRYPOINT / no project: an interactive shell by default
CMD ["/bin/bash"]
