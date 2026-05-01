# Webserv

*This project has been created as part of the 42 curriculum by <your_login>.*

---

## 📌 Description

The **Webserv** project consists of building a fully functional **HTTP web server in C++ (C++98 standard)** from scratch.

The goal is to understand how the web works at a low level by implementing the core mechanisms behind client-server communication using the HTTP protocol.

This project recreates the behavior of a real web server, handling incoming connections from web browsers, processing HTTP requests, and sending appropriate HTTP responses. All networking, parsing, and response handling are implemented manually using system calls.

---

## Folder Structure

```
webserv/
├─ Makefile
├─ README.md
├─ conf/
│  ├─ default.conf
│  ├─ examples/
│  │  ├─ static_site.conf
│  │  └─ cgi_upload.conf
│  └─ error_pages/
│     ├─ 404.html
│     └─ 50x.html
├─ www/
│  ├─ site1/
│  │  ├─ index.html
│  │  ├─ assets/
│  │  │  ├─ style.css
│  │  │  └─ logo.png
│  │  └─ downloads/
│  └─ site2/
│     └─ index.html
├─ cgi-bin/
│  ├─ hello.py
│  └─ upload.py
├─ uploads/
│  └─ .gitkeep
├─ include/
│  ├─ core/
│  │  ├─ Server.hpp
│  │  ├─ Connection.hpp
│  │  ├─ EventLoop.hpp              # poll()/select() wrapper
│  │  └─ Socket.hpp
│  ├─ http/
│  │  ├─ HttpRequest.hpp
│  │  ├─ HttpResponse.hpp
│  │  ├─ HttpParser.hpp
│  │  ├─ HttpStatus.hpp
│  │  └─ MimeTypes.hpp
│  ├─ config/
│  │  ├─ Config.hpp                 # parsed model (servers/locations)
│  │  ├─ ConfigParser.hpp
│  │  └─ ConfigTokenizer.hpp
│  ├─ routing/
│  │  ├─ Router.hpp                 # choose location block, method checks
│  │  └─ Location.hpp
│  ├─ cgi/
│  │  ├─ CgiHandler.hpp
│  │  └─ CgiEnv.hpp                 # env var builder
│  └─ utils/
│     ├─ Logger.hpp
│     ├─ String.hpp                 # split/trim helpers, etc.
│     ├─ FileSystem.hpp             # stat/open/read helpers
│     └─ Error.hpp                  # exceptions/status mapping
├─ src/
│  ├─ main.cpp
│  ├─ core/
│  │  ├─ Server.cpp
│  │  ├─ Connection.cpp
│  │  ├─ EventLoop.cpp
│  │  └─ Socket.cpp
│  ├─ http/
│  │  ├─ HttpRequest.cpp
│  │  ├─ HttpResponse.cpp
│  │  ├─ HttpParser.cpp
│  │  ├─ HttpStatus.cpp
│  │  └─ MimeTypes.cpp
│  ├─ config/
│  │  ├─ Config.cpp
│  │  ├─ ConfigParser.cpp
│  │  └─ ConfigTokenizer.cpp
│  ├─ routing/
│  │  ├─ Router.cpp
│  │  └─ Location.cpp
│  ├─ cgi/
│  │  ├─ CgiHandler.cpp
│  │  └─ CgiEnv.cpp
│  └─ utils/
│     ├─ Logger.cpp
│     ├─ String.cpp
│     ├─ FileSystem.cpp
│     └─ Error.cpp
└─ .build/
└─ (object files, binaries, etc. — ideally gitignored)
```

## 🎯 Objectives

- Understand the **HTTP protocol**
- Learn **TCP/IP socket programming**
- Build a **non-blocking server**
- Handle multiple clients simultaneously
- Implement HTTP methods:
  - `GET`
  - `POST`
  - `DELETE`
- Serve **static websites**
- Handle file uploads and CGI execution

---

## ⚙️ Features

### 1. Non-blocking Architecture
- Uses `poll()` (or equivalent) for all I/O operations
- Handles multiple clients in a single event loop
- Monitors read and write operations simultaneously

---

### 2. HTTP Request Handling
- Parses HTTP requests
- Validates headers and structure
- Returns correct HTTP responses and status codes
- Ensures no request hangs indefinitely

---

### 3. Configuration File
The server is configured via a file (similar to NGINX):

- Define multiple ports and interfaces
- Configure routes (URLs)
- Set:
  - Allowed HTTP methods
  - Root directories
  - Index files
  - Directory listing
  - Upload paths
  - Redirections
  - Custom error pages

---

### 4. Static File Serving
- Serves HTML, CSS, images, and other files
- Handles missing files with proper error responses

---

### 5. File Uploads
- Supports client file uploads via POST
- Stores files in configured locations
- Enforces size limits

---

### 6. CGI Support
- Executes external scripts (e.g., PHP, Python)
- Passes request data through environment variables
- Returns script output as HTTP responses

---

### 7. Error Handling
- Must never crash
- Handles invalid requests and disconnections
- Provides default error pages

---

### 8. Multi-port Support
- Listens on multiple ports
- Serves different configurations per port

---

## 🧠 Technical Constraints

- Language: **C++98**
- No external libraries allowed
- Compilation flags:
  ```bash
  -Wall -Wextra -Werror -std=c++98
