# demo local instance (generated for worldman demo)
SHELL = /bin/bash
.PHONY: up down addr ports

ID = demo
ROOT = $(CURDIR)

HOST_BACKEND_HTTP_PORT ?= 6369
HOST_BACKEND_HTTPS_PORT ?= 6370
HOST_WEB_HTTP_PORT ?= 8369
HOST_WEB_HTTPS_PORT ?= 8370
HOST_MOBILE_WEB_PORT ?= 18369

addr:
	@echo "backend http  $(HOST_BACKEND_HTTP_PORT)"
	@echo "backend https $(HOST_BACKEND_HTTPS_PORT)"
	@echo "web http      $(HOST_WEB_HTTP_PORT)"
	@echo "web https     $(HOST_WEB_HTTPS_PORT)"
	@echo "mobile web    $(HOST_MOBILE_WEB_PORT)"

ports:
	@wmm port -v -p 369 2>/dev/null || true

up:
	@echo "Add docker-compose via: wmm docker init && wmm docker install local"
	@exit 1
