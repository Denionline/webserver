*This project has been created as part of the 42 curriculum by dximenes, nsaraiva, alebarbo.*

# webserv

## Description
`webserv` is a custom HTTP server written in **C++98**.

The goal of the project is to understand how a real web server works at a low level: socket lifecycle, event-driven I/O, HTTP request parsing, routing through a config file, static file serving, uploads, CGI execution, and error handling.

This implementation is based on a **single non-blocking epoll loop** and supports multiple listening sockets configured through `.conf` files.

### Implemented features
- Non-blocking server using `epoll`.
- Multiple listeners (`host:port`) from configuration.
- HTTP methods: `GET`, `POST`, `DELETE` (and `HEAD` handling via `GET` logic).
- Static file serving with MIME type detection.
- Route matching by longest prefix (`location` blocks).
- Route-level method filtering (`405 Method Not Allowed` + `Allow` header).
- Upload support via `upload_dir`.
- Directory listing support (`autoindex`) and index-file serving.
- Route redirections (`return` directive).
- CGI execution by extension mapping (`cgi .ext /path/to/interpreter`).
- Configurable max request body size at server/location level.
- Custom error pages (with fallback default generated HTML).
- Connection timeout and CGI timeout handling.

## Instructions
### 1) Build
```bash
make
```

### 2) Run
```bash
./webserv conf/default.conf
```

> Important: this code expects a configuration file argument.

### 3) Open in browser
With default sample config:
- http://127.0.0.1:9090/
- http://127.0.0.1:9090/uploads
- http://127.0.0.1:9090/storage

### 4) Test with curl
Upload text:
```bash
curl -i -X POST --data 'hello webserv' http://127.0.0.1:9090/upload/test.txt
```

Fetch uploaded file:
```bash
curl -i http://127.0.0.1:9090/upload/test.txt
```

Delete uploaded file:
```bash
curl -i -X DELETE http://127.0.0.1:9090/upload/test.txt
```

### 5) Configuration notes
Sample configs are in:
- `conf/default.conf`
- `conf/tester.conf`

Paths inside these files are absolute in this repository version. Adjust `root`, `upload_dir`, and CGI interpreter paths for your machine before running evaluations.

## Project structure
- `src/core/`: sockets, server bootstrap, epoll loop, connection state machine.
- `src/http/`: HTTP parser, request/response objects, request handler.
- `src/config/`: tokenizer, parser, semantic validation for config files.
- `src/cgi/`: CGI process setup, environment/argv, output parsing.
- `src/utils/`: signal handling.
- `conf/`: runtime configuration and custom error pages.
- `www/`: static pages for home/upload/storage demos.

## Resources
### HTTP and server references
- RFC 7230 / RFC 7231 (HTTP/1.1 message syntax and semantics)
- MDN HTTP documentation: https://developer.mozilla.org/en-US/docs/Web/HTTP
- NGINX docs (behavior comparison and config inspiration): https://nginx.org/en/docs/
- `man 2 epoll`, `man 2 socket`, `man 2 recv`, `man 2 send`, `man 2 execve`

### C++98 and system programming
- cppreference (language/library reference): https://en.cppreference.com/
- Beej’s Guide to Network Programming: https://beej.us/guide/bgnet/

### How AI was used
AI assistance was used to support productivity tasks while keeping full ownership of implementation decisions:
- reviewing and rewriting documentation wording,
- checking architecture summaries,
- suggesting test cases and edge-case checklists,
- helping draft this README.

All generated content was manually reviewed and adapted to match the actual codebase behavior.
