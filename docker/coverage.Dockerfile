# Test coverage build container
# Used Lecture 4 Slide 48 as reference
# Used ChatGPT to check for correctness

# Define builder stage
FROM minion:base AS builder

# Copy source code into image 
WORKDIR /usr/src/project
COPY . .

# Create build_coverage directory
WORKDIR /usr/src/project/build_coverage

# Run coverage report
RUN cmake -DCMAKE_BUILD_TYPE=Coverage ..
RUN make coverage