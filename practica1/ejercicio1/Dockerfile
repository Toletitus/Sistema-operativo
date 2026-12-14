# Jaula para malla.c : si hace fork-bomb, muere el contenedor, no tu PC.
# Build: docker build -t malla-jaula .
# Run (ver run-malla-docker.sh): con --pids-limit + --memory + timeout
FROM gcc:13-bookworm AS build
WORKDIR /src
COPY malla.c .
RUN gcc -Wall -O2 malla.c -o /malla

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends psmisc && rm -rf /var/lib/apt/lists/*
COPY --from=build /malla /malla
# Usuario no-root por seguridad
RUN useradd -m runner
USER runner
WORKDIR /tmp
ENTRYPOINT ["/malla"]
# Por defecto args seguros. Cambia a 3 3 si quieres, nunca pongas 10 10 a la primera.
CMD ["2", "2"]
