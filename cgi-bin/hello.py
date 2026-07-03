#!/usr/bin/env python3
# desc: Python — dumps the request as JSON
import os
import sys
import json
import datetime
from urllib.parse import parse_qs

method = os.environ.get("REQUEST_METHOD", "")
query_string = os.environ.get("QUERY_STRING", "")
content_length = int(os.environ.get("CONTENT_LENGTH") or 0)

body = sys.stdin.buffer.read(content_length).decode("utf-8", "replace") if content_length > 0 else ""

query = {k: v if len(v) > 1 else v[0] for k, v in parse_qs(query_string).items()}

form = {}
content_type = os.environ.get("CONTENT_TYPE", "")
if body and content_type.startswith("application/x-www-form-urlencoded"):
	form = {k: v if len(v) > 1 else v[0] for k, v in parse_qs(body).items()}

http_headers = {
	key[5:].replace("_", "-").title(): value
	for key, value in os.environ.items()
	if key.startswith("HTTP_")
}

payload = {
	"message": "Hello from the CGI script!",
	"served_at": datetime.datetime.now().isoformat(),
	"request": {
		"method": method,
		"query_string": query_string,
		"query": query,
		"body": body,
		"form": form,
	},
	"headers": http_headers,
	"env": {
		"SERVER_SOFTWARE": os.environ.get("SERVER_SOFTWARE", ""),
		"SERVER_PROTOCOL": os.environ.get("SERVER_PROTOCOL", ""),
		"SERVER_NAME": os.environ.get("SERVER_NAME", ""),
		"SERVER_PORT": os.environ.get("SERVER_PORT", ""),
		"GATEWAY_INTERFACE": os.environ.get("GATEWAY_INTERFACE", ""),
		"SCRIPT_FILENAME": os.environ.get("SCRIPT_FILENAME", ""),
		"PATH_INFO": os.environ.get("PATH_INFO", ""),
		"CONTENT_TYPE": content_type,
		"CONTENT_LENGTH": os.environ.get("CONTENT_LENGTH", ""),
	},
}

body_out = json.dumps(payload, indent=2)

print("Content-Type: application/json")
print(f"Content-Length: {len(body_out)}")
print()
print(body_out)
