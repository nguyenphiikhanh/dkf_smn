# Stage 1: Build App
FROM node:22-alpine AS build-stage
WORKDIR /app
COPY package*.json ./
RUN npm ci
COPY . .
RUN npm run build && \
    find dist -type f \( -name "*.map" \) -delete && \
    find dist -type f \( \
      -name "*.html" -o \
      -name "*.css" -o \
      -name "*.js" -o \
      -name "*.json" -o \
      -name "*.xml" -o \
      -name "*.txt" -o \
      -name "*.svg" \
      \) -exec sh -c 'gzip -9 "{}"' \;

#stage 2 : build a small http server to serve the static files
FROM alpine:3.22.2 AS http-server-builder

RUN apk add --no-cache g++ make linux-headers wget zlib-dev zlib-static upx

WORKDIR /src

RUN wget https://raw.githubusercontent.com/yhirose/cpp-httplib/master/httplib.h

COPY ./infra/webserver/server.cpp .

#static build of a small http server using cpp-httplib
RUN g++ -Os -static -pthread -std=c++17 \
    -ffunction-sections -fdata-sections -Wl,--gc-sections \
    server.cpp -o server

#strip and upx compress the binary
RUN strip --strip-all server && \
    upx --best --lzma server || true

# create nobody user
RUN echo "nobody:x:65534:65534:nobody:/:/sbin/nologin" > /passwd && \
    echo "nobody:x:65534:" > /group

#stage 3 : RUN
FROM scratch

COPY --from=http-server-builder /passwd /etc/passwd
COPY --from=http-server-builder /group /etc/group

COPY --from=http-server-builder /src/server /server

#built app files
COPY --from=build-stage --chown=nobody:nobody /app/dist /app/html

EXPOSE 8080

USER 65534

ENTRYPOINT ["/server"]