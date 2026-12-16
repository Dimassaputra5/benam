# syntax=docker/dockerfile:1

FROM golang:1.24-alpine AS builder

RUN apk add --no-cache git

# Build D2 CLI directly from official source (github.com/d2lang/d2)
RUN CGO_ENABLED=0 go install oss.terrastruct.com/d2@latest

FROM alpine:3.21

RUN apk add --no-cache \
    ca-certificates \
    fontconfig \
    rsvg-convert \
    ttf-dejavu

COPY --from=builder /go/bin/d2 /usr/local/bin/d2

WORKDIR /workspace

EXPOSE 8080 8081

ENTRYPOINT ["d2"]
