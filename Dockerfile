FROM ps2dev/ps2dev:latest

RUN apk add --no-cache make mpfr mpc mpc1 cdrkit

WORKDIR /home/src