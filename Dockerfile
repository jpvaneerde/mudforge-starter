FROM rust:1.97-bookworm AS build
RUN apt-get update && apt-get install -y --no-install-recommends cmake
WORKDIR /src
COPY Cargo.toml Cargo.lock ./
COPY src src
COPY web web
RUN cargo build --release --locked

FROM debian:bookworm-slim
# root certificates, to talk to Google and Microsoft
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=build /src/target/release/mudforge /usr/local/bin/mudforge
COPY --chown=10001:10001 lib lib
RUN mkdir -p lib/data lib/room/built lib/area/built lib/wizards && chown 10001:10001 lib/data lib/room/built lib/area/built lib/wizards
USER 10001
ENV MUD_LIB=/app/lib
EXPOSE 4443 8080
ENTRYPOINT ["mudforge"]
