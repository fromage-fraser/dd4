# Dockerfile for the DD4 MUD server.

FROM gcc:9.5 AS build
COPY server/src /dd4/src
WORKDIR /dd4/src
RUN make clean && make -j4

# Match the builder's Debian release so DD4 can load the resolver and OpenSSL.
FROM debian:bullseye-slim AS server
COPY --from=build /usr/lib/*-linux-gnu/libcrypto.so.* /usr/lib/
COPY --from=build /dd4/src/dd4 /dd4/bin/dd4
RUN mkdir -p /dd4/external/area && \
    mkdir -p /dd4/external/player
WORKDIR /dd4/external/area
EXPOSE 8888
CMD ["/dd4/bin/dd4"]
