# Webserv

*This project has been created as part of the 42 curriculum by <your_login>.*

---

## 📌 Description

The **Webserv** project consists of building a fully functional **HTTP web server in C++ (C++98 standard)** from scratch.

The goal is to understand how the web works at a low level by implementing the core mechanisms behind client-server communication using the HTTP protocol.

This project recreates the behavior of a real web server, handling incoming connections from web browsers, processing HTTP requests, and sending appropriate HTTP responses. All networking, parsing, and response handling are implemented manually using system calls.

---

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
