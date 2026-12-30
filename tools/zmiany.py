# Porównywanie kolejnych wartości sygnałów.
"""Wypisz zmiany sygnałów testowych. Bez klasyfikowania regeneracji."""
import csv
import sys

def changes(rows):
    recent = {}
    for row in rows:
        key = row["zapytanie"]
        if key not in ("22163B", "22167D", "221AD4","221AD3","221AC2","2211C1",
                       "221AC0","221AC9","221AC8","22115C","221ACD","229D63","0180","018B"):
            continue
        if row["status"] != "OK":
            recent.pop(key, None)
            yield (row["start_ms"],row["ms"],key,"brak danych",row["wynik"])
            continue
        now = int(row["ms"])
        value = row["wynik"]
        old = recent.get(key)
        if not old or old[0] != row["start_ms"] or not 0 <= now-old[1] < 25000:
            before = "początek lub luka"
        elif old[2] != value:
            before = old[2]
        else:
            before = None
        if before is not None:
            yield (row["start_ms"],now,key,before,value)
        recent[key] = row["start_ms"],now,value

if __name__ == "__main__":
    if len(sys.argv)!=2:
        sys.exit("python tools/zmiany.py plik.csv")
    with open(sys.argv[1],encoding="utf-8-sig",newline="") as stream:
        print("start_ms;ms;zapytanie;poprzednio;teraz")
        for record in changes(csv.DictReader(stream,delimiter=";")):
            print(*record,sep=";")
