ARG PS2DEV_IMAGE=ps2dev/ps2dev:latest
FROM ${PS2DEV_IMAGE}

RUN apk add --no-cache make mpfr mpc mpc1 cdrkit cmake

RUN --mount=from=ps2gl,target=/opt/ps2gl \
    cmake -S /opt/ps2gl -B /tmp/ps2gl-build -DBUILD_GLUT=OFF \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PS2SDK/ports" \
    && cmake --build /tmp/ps2gl-build --parallel \
    && cmake --install /tmp/ps2gl-build

WORKDIR /home/src
