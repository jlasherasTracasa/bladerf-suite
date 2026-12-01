#!/usr/bin/env python3
"""insertar_antes.py — Inserta el contenido de un fichero justo antes de una línea ancla.

Uso: python3 -I openspec/herramientas/insertar_antes.py <destino> '<línea ancla exacta>' <fichero_a_insertar>

Por qué existe: pegar a mano bloques largos en un fichero grande es donde más se equivoca un
agente. Esta orden es determinista y se puede repetir sin miedo:
  - la línea ancla debe aparecer EXACTAMENTE una vez en el destino (si no, no toca nada);
  - si el bloque ya está insertado, no hace nada y lo dice.
Última línea de la salida: "INSERTADO", "YA ESTABA" o "ERROR: ...". Sale con 0 salvo error.
"""
import sys


def main():
    if len(sys.argv) != 4:
        print("ERROR: uso: insertar_antes.py <destino> '<línea ancla>' <fichero_a_insertar>")
        return 2
    destino, ancla, origen = sys.argv[1:]
    texto = open(destino, encoding="utf-8").read()
    bloque = open(origen, encoding="utf-8").read()
    if not bloque.endswith("\n"):
        bloque += "\n"
    if bloque in texto:
        print("YA ESTABA")
        return 0
    lineas = texto.split("\n")
    donde = [i for i, l in enumerate(lineas) if l == ancla]
    if len(donde) != 1:
        print(f"ERROR: la línea ancla aparece {len(donde)} veces en {destino} (debe aparecer 1)")
        return 1
    nuevo = "\n".join(lineas[: donde[0]]) + "\n" + bloque + "\n".join(lineas[donde[0]:])
    open(destino, "w", encoding="utf-8").write(nuevo)
    print("INSERTADO")
    return 0


if __name__ == "__main__":
    sys.exit(main())
