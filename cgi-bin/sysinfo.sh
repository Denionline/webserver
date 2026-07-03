#!/bin/bash
# desc: Bash — prints server system info

echo "Content-Type: text/plain"
echo ""
echo "=== System Info (via Bash CGI) ==="
echo "Uname:           $(uname -a)"
echo "Uptime:          $(uptime)"
echo "Server software: $SERVER_SOFTWARE"
echo "Gateway iface:   $GATEWAY_INTERFACE"
