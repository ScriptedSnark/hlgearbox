ARG PS2DEV_IMAGE=ps2dev/ps2dev:latest
FROM ${PS2DEV_IMAGE}

RUN apk add --no-cache make mpfr mpc mpc1 cdrkit cmake

# Round float constants to nearest
COPY utils/ee_float/ee_float.cpp /tmp/ee_float.cpp
RUN apk add --no-cache --virtual .plugin-deps g++ gmp-dev \
    && plugin="$(mips64r5900el-ps2-elf-gcc -print-file-name=plugin)" \
    && g++ -shared -fPIC -fno-rtti -fno-exceptions -O2 -I"$plugin/include" /tmp/ee_float.cpp -o "$plugin/ee_float.so" \
    && apk del .plugin-deps

RUN --mount=from=ps2gl,target=/opt/ps2gl \
    cmake -S /opt/ps2gl -B /tmp/ps2gl-build -DBUILD_GLUT=OFF \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PS2SDK/ports" \
    && cmake --build /tmp/ps2gl-build --parallel \
    && cmake --install /tmp/ps2gl-build

WORKDIR /home/src
