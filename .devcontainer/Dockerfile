# Dev container for the local course search engine (C++20, CMake).
# Fedora matches the laptop, so this doubles as the clean-Fedora build check.
# Pin the tag (for example fedora:43) once everything builds.
FROM fedora:latest

RUN dnf install -y \
        gcc-c++ \
        cmake \
        ninja-build \
        make \
        gdb \
        git \
        poppler-utils \
        clang-tools-extra \
        libasan \
        libubsan \
        libicu-devel \
    && dnf clean all

# Non-root user with UID 1000 so files made in the container belong to you on the host.
ARG USERNAME=dev
ARG UID=1000
ARG GID=1000
RUN groupadd --gid ${GID} ${USERNAME} \
    && useradd --uid ${UID} --gid ${GID} -m ${USERNAME}

USER ${USERNAME}
WORKDIR /workspace

RUN curl -fsSL https://claude.ai/install.sh | bash
ENV PATH="/home/${USERNAME}/.local/bin:$PATH"
RUN mkdir -p "$HOME/.claude"