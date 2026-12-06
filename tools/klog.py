#!/usr/bin/env python3
"""Запись консоли прошивки cr-v-scan в лог и CSV.

Примеры:
    python3 tools/klog.py /dev/ttyUSB0 --cmd "dump"
    python3 tools/klog.py /dev/ttyUSB0 --cmd "watch 10 10 100" --note idle-cold
    python3 tools/klog.py --parse logs/2026-12-06-120000.log   # только пересобрать CSV

Пока идёт запись, введённая строка уходит в консоль как команда; пустая строка (Enter) — как «стоп».
Пишет:
    logs/<время>[-note].log  все строки с меткой времени ПК
    logs/<время>[-note].csv  строки RD: host_time, ms, addr, len, status, b0..b15

Зависимость: pyserial (pip install pyserial).
"""
from __future__ import annotations

import argparse
import csv
import datetime as dt
import sys
import threading
import time
from pathlib import Path

CSV_HEADER = ["host_time", "ms", "addr", "len", "status"] + [f"b{i:02d}" for i in range(16)]


def parse_rd(line: str) -> list[str] | None:
    """'RD 1234 10 16 ok AA BB ..' -> [ms, addr, len, status, bytes...]"""
    parts = line.split()
    if len(parts) < 5 or parts[0] != "RD":
        return None
    ms, addr, length, status = parts[1:5]
    data = parts[5:] if status == "ok" else []
    return [ms, addr, length, status] + data[:16]


def log_to_csv(log_path: Path, csv_path: Path) -> int:
    rows = 0
    with log_path.open(encoding="utf-8") as src, csv_path.open("w", newline="") as dst:
        w = csv.writer(dst)
        w.writerow(CSV_HEADER)
        for raw in src:
            host_time, _, line = raw.rstrip("\n").partition("\t")
            rec = parse_rd(line)
            if rec:
                w.writerow([host_time] + rec)
                rows += 1
    return rows


def capture(port: str, cmd: str | None, note: str | None, outdir: Path) -> None:
    import serial  # pyserial

    outdir.mkdir(parents=True, exist_ok=True)
    stamp = dt.datetime.now().strftime("%Y-%m-%d-%H%M%S")
    base = outdir / (stamp + (f"-{note}" if note else ""))
    log_path, csv_path = base.with_suffix(".log"), base.with_suffix(".csv")

    ser = serial.Serial(port, 115200, timeout=0.1)
    time.sleep(0.3)
    stop = threading.Event()

    def send(text: str) -> None:
        ser.write((text + "\n").encode())

    def stdin_reader() -> None:
        for user_line in sys.stdin:
            send(user_line.strip() or " ")  # пустая строка останавливает watch/live
        stop.set()

    threading.Thread(target=stdin_reader, daemon=True).start()
    if cmd:
        send(cmd)

    print(f"# пишу в {log_path} (Ctrl+C — выход)")
    buf = b""
    with log_path.open("w", encoding="utf-8") as log, \
            csv_path.open("w", newline="") as csv_file:
        w = csv.writer(csv_file)
        w.writerow(CSV_HEADER)
        try:
            while not stop.is_set():
                buf += ser.read(256)
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    line = raw.decode("utf-8", "replace").strip().lstrip("> ").strip()
                    if not line:
                        continue
                    now = dt.datetime.now().isoformat(timespec="milliseconds")
                    print(line)
                    log.write(f"{now}\t{line}\n")
                    rec = parse_rd(line)
                    if rec:
                        w.writerow([now] + rec)
                log.flush()
                csv_file.flush()
        except KeyboardInterrupt:
            pass
    ser.close()


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port", nargs="?", help="последовательный порт, например /dev/ttyUSB0 или COM3")
    ap.add_argument("--cmd", help="команда, которую отправить сразу после подключения")
    ap.add_argument("--note", help="метка в имени файла (idle-cold, 3000rpm …)")
    ap.add_argument("--out", type=Path, default=Path("logs"), help="папка для логов")
    ap.add_argument("--parse", type=Path, help="пересобрать CSV из готового .log")
    args = ap.parse_args()

    if args.parse:
        n = log_to_csv(args.parse, args.parse.with_suffix(".csv"))
        print(f"# {n} строк RD -> {args.parse.with_suffix('.csv')}")
        return
    if not args.port:
        ap.error("нужен порт или --parse")
    capture(args.port, args.cmd, args.note, args.out)


if __name__ == "__main__":
    main()
