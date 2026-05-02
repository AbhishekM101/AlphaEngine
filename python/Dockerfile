FROM python:3.11-slim

ENV PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1 \
    MPLBACKEND=Agg \
    PIP_DISABLE_PIP_VERSION_CHECK=1

WORKDIR /app

COPY requirements.txt ./
RUN pip install --no-cache-dir -r requirements.txt

COPY alphaengine ./alphaengine
COPY run_backtest.py ./run_backtest.py
COPY tests ./tests

EXPOSE 8888

CMD ["python", "run_backtest.py", "--synthetic", "--out", "/data/output"]
