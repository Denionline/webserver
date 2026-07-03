#!/bin/bash
# desc: Bash — greets you with request env vars

echo "Content-Type: text/plain"
echo ""
echo "Hello from a Bash CGI script!"
echo "Method:      $REQUEST_METHOD"
echo "Query:       $QUERY_STRING"
echo "Server time: $(date)"
echo "Running as:  $(whoami)"
echo "Script path: $SCRIPT_FILENAME"
