### Build/test container ###
# Define builder stage
FROM minion:base AS builder

# Share work directory
COPY . /usr/src/project
WORKDIR /usr/src/project/build

# Build and test
RUN cmake ..
RUN make
RUN ctest --output-on-failure


### Deploy container ###
# Define deploy stage
FROM ubuntu:noble AS deploy

COPY --from=builder /usr/src/project/build/bin/webserver .
COPY --from=builder /usr/src/project/build/server.conf .

ENV LOG_DIR=/tmp/minion_logs

EXPOSE 80

# Use ENTRYPOINT to specify the binary name
ENTRYPOINT ["./webserver"]

# Use CMD to specify arguments to ENTRYPOINT
CMD ["server.conf"]
