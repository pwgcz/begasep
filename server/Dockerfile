FROM gcc:14
WORKDIR /app
COPY src/ .
RUN make
EXPOSE 2222
CMD ["./server", "-v"]
