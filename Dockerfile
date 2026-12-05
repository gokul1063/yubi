# syntax=docker/dockerfile:1

# ---------- build ----------
FROM gcc:13.3.0-bookworm@sha256:1d71f0f3450214bef38fe09e6f610fb6cca90cf97b43f4ce845bfc32a4168818 AS build
WORKDIR /src
COPY Makefile ./
COPY src ./src
RUN make build

# ---------- test ----------
# The image build fails if any test fails.
FROM python:3.12-slim-bookworm@sha256:44cf1793efa7c7a476bb0f2cff81443f4a072c90c1cb127e2924933daa3e8c64 AS test
WORKDIR /app
ENV PYTHONDONTWRITEBYTECODE=1
COPY requirements.txt ./
RUN pip install --no-cache-dir --disable-pip-version-check -r requirements.txt
COPY --from=build /src/build/bondprice /app/build/bondprice
COPY tests ./tests
COPY src/ui ./src/ui
COPY data ./data
ENV BONDPRICE_BIN=/app/build/bondprice
RUN python -m pytest -q -p no:cacheprovider tests

# ---------- runtime ----------
FROM python:3.12-slim-bookworm@sha256:44cf1793efa7c7a476bb0f2cff81443f4a072c90c1cb127e2924933daa3e8c64 AS runtime
WORKDIR /app

# Reuse the pinned Python dependencies (pytest, hypothesis, QuantLib) from the
# test stage so the runtime image needs no network access.
COPY --from=test /usr/local/lib/python3.12/site-packages /usr/local/lib/python3.12/site-packages
COPY --from=build /src/build/bondprice /app/bondprice
COPY tests ./tests
COPY src/ui ./src/ui
COPY data ./data
COPY docker/entrypoint.sh /usr/local/bin/entrypoint.sh

RUN useradd --create-home --uid 10001 --shell /usr/sbin/nologin bond \
    && chmod +x /usr/local/bin/entrypoint.sh \
    && chown -R bond:bond /app

USER bond
ENV HOME=/tmp \
    PYTHONDONTWRITEBYTECODE=1 \
    BONDPRICE_BIN=/app/bondprice

ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
