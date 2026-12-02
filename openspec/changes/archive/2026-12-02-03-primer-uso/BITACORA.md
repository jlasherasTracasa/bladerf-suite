# Bitácora de 03-primer-uso
1.1 hecho: estado `## main...origin/main [ahead 11]` (push pendiente del usuario, aceptado por el orquestador)
1.2 hecho: Resumen: 51 correctos, 0 fallidos
1.3 hecho: ENCAJAN (referencia.patch y docs.patch aplican sin cambios)
1.4 hecho: INSERTADO; `node --check` ok, 1 suite primeruso insertada antes de suites.persistencia
2.1 hecho: 14 términos en web/js/glossary.js
2.2 hecho: 1 línea con los botones btn-tour y btn-gloss en el diálogo de ayuda
2.3 hecho: 3 coincidencias (gloss-dlg, gloss-q type=text, gloss-list)
2.4 hecho: 2 atributos data-term (dbfs, squelch)
3.1 hecho: 6 pasos en web/js/tour.js
3.2 hecho: 5 coincidencias de la tarjeta del recorrido en index.html
3.3 hecho: 3 líneas de estilos al final de app.css
3.4 hecho: 3 referencias a initGlossary/initTour en main.js
3.5 hecho: 2 órdenes nuevas en la paleta
3.6 hecho: batería primeruso 31/31 comprobaciones correctas
4.1 hecho: 0 / 1 / 1 (textos de estado vacío sustituidos)
4.2 hecho: 1 y 1 (make help y make -n demo)
4.3 hecho: 1 y 0 (texto en main.c, compilación sin avisos)
4.4 hecho: 4 eventos "proto":"rds" en la demo de 8 s (no abre la placa)
4.5 hecho: VERIFICAR web: PASA (batería primeruso 31/31) y VERIFICAR demo: PASA (demo 4 eventos)
5.1 hecho: Resumen: 51 correctos, 0 fallidos
5.2 hecho: 560/560 comprobaciones correctas; 0 FALLA; 2 PROCESO CAÍDO código 0 (reinicio intencionado, batería persistencia)
5.3 preparado (sin marcar): git add de 11 ficheros; ENTREGA: PASA (nivel web, árbol 678259e0e97c558b0189dfe5933eec68dcb61f64); MENSAJE: VALE. Commit pendiente del orquestador: git commit -m "Primer uso: glosario, recorrido guiado de 6 pasos, aviso de primera visita, estados vacíos con instrucciones y make demo sin placa"
5.3 hecho: commit 4f6a536 (lo hizo el orquestador; webtest 560/560)
5.4 hecho: docs.patch aplicado; GUIA.md `make demo` 1 y PLAN.md `W11a✔` 1; linkcheck OK (371 enlaces comprobados, rotos: 0)
5.5 preparado (sin marcar): git add docs/uso/GUIA.md PLAN.md; ENTREGA: PASA (nivel politica, árbol 54b881be31bbca9d2bb951a5be7d927913dd91cf); MENSAJE: VALE. Commit pendiente del orquestador: git commit -m "Documentación del primer uso: glosario, recorrido guiado y modo demostración en la guía y en el plan"
6.1 hecho: make ci todo en verde, 0 FALLO (1287 s): check-cuda 122 s, check-nocuda 108 s, san 276 s, web 465 s, fuzz 64 s, tsan 179 s, realtest 27 s, bench 46 s, linkcheck 0 s
6.2 hecho: verificar.sh todo → FALLA (3) solo por el commit 5.5 pendiente: `FALLA: nada preparado sin confirmar`, `FALLA: sin cambios fuera de openspec/`, `FALLA: docs/uso/GUIA.md confirmado`; todo el resto vale (primeruso 31/31, demo 4 eventos RDS, docs OK). No se marca hasta que el orquestador haga el commit 5.5.
5.5 hecho: commit 0b1c7ca (lo hizo el orquestador)
6.2 hecho: VERIFICAR todo: PASA
6.3 hecho: push hecho por el usuario (2026-12-02); git status -sb = ## main...origin/main
6.4 preparado: git add openspec/changes/03-primer-uso (solo esa carpeta, no archive); pendiente commit de cierre (lo hace el orquestador)
6.4 hecho: commit 1338fd6 (cierre del cambio 03, lo hizo el orquestador)
6.5 hecho: openspec archive → cambio archivado como '2026-12-02-03-primer-uso'; ls openspec/specs | grep -c 'primer-uso|modo-demostracion' = 2
6.6: commit d3bfcad (lo hizo el orquestador). 6.7: resumen entregado; la validación con una persona sin experiencia (W11) queda pendiente del usuario.
