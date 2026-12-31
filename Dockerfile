ARG PS2DEV_IMAGE=ps2dev/ps2dev:latest
FROM ${PS2DEV_IMAGE}

RUN apk add --no-cache make mpfr mpc mpc1 cdrkit

# Round float constants to nearest
COPY utils/ee_float/ee_float.cpp /tmp/ee_float.cpp
RUN apk add --no-cache --virtual .plugin-deps g++ gmp-dev \
    && plugin="$(mips64r5900el-ps2-elf-gcc -print-file-name=plugin)" \
    && g++ -shared -fPIC -fno-rtti -fno-exceptions -O2 -I"$plugin/include" /tmp/ee_float.cpp -o "$plugin/ee_float.so" \
    && apk del .plugin-deps

WORKDIR /home/src
