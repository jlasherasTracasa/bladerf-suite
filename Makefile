# Makefile de BladeRF Lab (AGENTS.md §7)
#
#   make                  compila $(BUILD)/bladerf-lab (CUDA automático si hay nvcc)
#   make CUDA=0           sin GPU (usa src/gpu/*_stub.c)
#   make BUILD=build/a1   directorio de compilación propio (por agente)
#   make test             compila y ejecuta tests/test_*.c   (T=ais → solo tests/test_ais.c)
#   make SAN=1 test       con AddressSanitizer + UBSan
#   make check            todo con -Werror (en $(BUILD)/check) + todos los tests
#   make run              compila y arranca el servidor (puerto aleatorio; imprime la URL)
#   make run RUN_ARGS="--profile fm"   con opciones propias del servidor
#   make fpga             carga en la RAM de la FPGA la imagen lab validada (firmware/lab_validada.txt)
#   make fpga-stock       carga en la RAM de la FPGA la imagen de serie
#   make fpga-info        versión de la FPGA y datos USB de la placa
#   make help             lista de objetivos
#   make clean            borra $(BUILD)
#
# Las fuentes se buscan recursivamente en src/: basta con crear el fichero .c.
# Cada tests/test_*.c se enlaza con todos los objetos de src/ menos main.o.

BUILD ?= build
comma := ,
CC    := gcc

# --- CUDA: automático -----------------------------------------------------
# nvcc puede estar en el PATH o en /usr/local/cuda/bin. CUDA=0 lo desactiva.
NVCC ?= $(shell command -v nvcc 2>/dev/null || ([ -x /usr/local/cuda/bin/nvcc ] && echo /usr/local/cuda/bin/nvcc))
ifeq ($(CUDA),0)
  USE_CUDA :=
else ifneq ($(NVCC),)
  USE_CUDA := 1
endif
CUDA_HOME ?= $(abspath $(dir $(NVCC))/..)
CUDA_ARCH ?= sm_89

# --- Banderas --------------------------------------------------------------
OPT      := -O2
SANFLAGS :=
ifeq ($(SAN),1)
  OPT      := -O1
  SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
endif
WARN     := -Wall -Wextra
ifeq ($(WERROR),1)
  WARN += -Werror
endif
# libbladeRF: pkg-config da la 2.6.1 de /usr/local (la de /usr/lib es anterior); rpath para cargarla en ejecución.
BLADERF_CFLAGS := $(shell pkg-config --cflags libbladeRF 2>/dev/null)
BLADERF_LIBS   := $(shell pkg-config --libs libbladeRF 2>/dev/null)
BLADERF_RPATH  := $(patsubst -L%,-Wl$(comma)-rpath$(comma)%,$(filter -L%,$(BLADERF_LIBS)))
ifeq ($(strip $(BLADERF_LIBS)),)
  BLADERF_LIBS := -lbladeRF
endif
CFLAGS   := -std=c11 -D_GNU_SOURCE $(OPT) -g $(WARN) -march=native -Isrc $(BLADERF_CFLAGS) $(SANFLAGS) -MMD -MP
LDLIBS   := $(BLADERF_LIBS) $(BLADERF_RPATH) -lm -lpthread
NVFLAGS  := -O2 -arch=$(CUDA_ARCH) -Isrc
ifeq ($(USE_CUDA),1)
  LDLIBS += -L$(CUDA_HOME)/lib64 -Wl,-rpath,$(CUDA_HOME)/lib64 -lcudart -lstdc++
endif
LDFLAGS  := $(SANFLAGS)

# --- Fuentes ---------------------------------------------------------------
SRC_C  := $(shell find src -name '*.c' | sort)
SRC_CU := $(shell find src -name '*.cu' | sort)
ifeq ($(USE_CUDA),1)
  SRC_C := $(filter-out %_stub.c,$(SRC_C))
else
  SRC_CU :=
endif
OBJS      := $(patsubst %.c,$(BUILD)/obj/%.o,$(SRC_C)) $(patsubst %.cu,$(BUILD)/obj/%.o,$(SRC_CU))
MAIN_OBJ  := $(BUILD)/obj/src/main.o
LIB_OBJS  := $(filter-out $(MAIN_OBJ),$(OBJS))
BIN       := $(BUILD)/bladerf-lab

# --- Tests -----------------------------------------------------------------
ifdef T
  TESTS := test_$(T)
else
  TESTS := $(notdir $(basename $(wildcard tests/test_*.c)))
endif
TEST_BINS := $(addprefix $(BUILD)/tests/,$(TESTS))

.PHONY: all test check run demo fpga fpga-stock fpga-info help clean FORCE webtest
all: $(BIN)

# Las banderas se guardan en un sello: si cambian (SAN, CUDA, WERROR…) se recompila todo.
$(BUILD)/.flags: FORCE
	@mkdir -p $(BUILD)
	@echo '$(CC) $(CFLAGS) $(NVFLAGS) $(USE_CUDA) $(LDLIBS)' | cmp -s - $@ || echo '$(CC) $(CFLAGS) $(NVFLAGS) $(USE_CUDA) $(LDLIBS)' > $@

$(BIN): $(OBJS)
	@echo "  ENLAZA $@  (CUDA: $(if $(USE_CUDA),sí,no))"
	@$(CC) $(LDFLAGS) $(OBJS) -o $@ $(LDLIBS)

$(BUILD)/obj/%.o: %.c $(BUILD)/.flags
	@mkdir -p $(dir $@)
	@echo "  CC     $<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/obj/%.o: %.cu $(BUILD)/.flags
	@mkdir -p $(dir $@)
	@echo "  NVCC   $<"
	@$(NVCC) $(NVFLAGS) -MMD -c $< -o $@

$(BUILD)/tests/%: tests/%.c $(LIB_OBJS) $(wildcard tests/*.h)
	@mkdir -p $(dir $@)
	@echo "  TEST   $<"
	@$(CC) $(CFLAGS) -Itests $< $(LIB_OBJS) -o $@ $(LDFLAGS) $(LDLIBS)

test: $(BIN) $(TEST_BINS)
	@tests/run_tests.sh $(BUILD)/tests $(TESTS)

check:
	@$(MAKE) --no-print-directory BUILD=$(BUILD)/check WERROR=1 all test

# --- Servidor y FPGA ------------------------------------------------------
# La FPGA se carga SOLO en la RAM de la configuración (volátil): al desconectar la placa vuelve la
# imagen de serie de la flash. La flash NUNCA se escribe desde aquí (ni -L, ni -f, ni autoload).
FPGA_OUT := firmware/out
# Solo la imagen lab validada (firmware/lab_validada.txt: nombre.rbf y sha256); nunca la más reciente.
FPGA_LAB_NAME := $(shell grep -v '^\#' firmware/lab_validada.txt 2>/dev/null | awk 'NF{print $$1; exit}')
FPGA_LAB_SHA  := $(shell grep -v '^\#' firmware/lab_validada.txt 2>/dev/null | awk 'NF{print $$2; exit}')
FPGA_LAB_RBF = $(if $(FPGA_LAB_NAME),$(if $(wildcard $(FPGA_OUT)/$(FPGA_LAB_NAME)),$(FPGA_OUT)/$(FPGA_LAB_NAME)))
FPGA_STOCK_RBF := $(FPGA_OUT)/hosted-xA9-stock-0.16.0.rbf

# Carga en RAM de la imagen $(1), comprobando antes su SHA-256 contra el .sha256 que la acompaña.
# Se compara solo el hash (la primera columna): el .sha256 de la imagen de serie cita otro nombre de fichero.
define FPGA_RAM_LOAD
@f="$(1)"; \
	if [ -z "$$f" ] || [ ! -f "$$f" ]; then echo "ERROR: no existe la imagen $(1) (en $(FPGA_OUT)/). Nada se ha cargado." >&2; exit 1; fi; \
	if [ ! -f "$$f.sha256" ]; then echo "ERROR: falta $$f.sha256: sin suma no se carga." >&2; exit 1; fi; \
	esperada=$$(awk '{print $$1; exit}' "$$f.sha256"); \
	real=$$(sha256sum "$$f" | awk '{print $$1}'); \
	if [ "$$esperada" != "$$real" ]; then echo "ERROR: SHA-256 no coincide para $$f (esperada $$esperada, leída $$real). Nada se ha cargado." >&2; exit 1; fi; \
	echo "Imagen verificada: $$f (sha256 $$real)"; \
	if systemctl is-active --quiet openwebrx 2>/dev/null; then echo "AVISO: el servicio openwebrx está activo y puede tener la placa abierta; si la carga falla, páralo tú." >&2; fi; \
	if pgrep -x bladerf-lab >/dev/null 2>&1; then echo "AVISO: bladerf-lab está en ejecución y puede tener la placa abierta." >&2; fi; \
	echo "Se carga en RAM; la flash no se toca; al desconectar vuelve la de serie."; \
	bladeRF-cli -l "$$f"
endef

# Arranca el servidor con la web de este árbol. Sin --port: el puerto es aleatorio y el servidor imprime la URL.
run: $(BIN)
	@if [ -z "$(FPGA_LAB_RBF)" ]; then echo "AVISO: no hay imagen lab validada (firmware/lab_validada.txt y su .rbf en $(FPGA_OUT)/). Se genera con firmware/build_lab.sh (~20 min con Quartus). Arranco igualmente con la imagen de serie." >&2; fi
	$(BIN) --web web $(RUN_ARGS) $(ARGS)

# Modo demostración: sin placa. Genera una emisora de FM con RDS sintética y la reproduce en bucle.
# No abre el bladeRF ni carga ninguna FPGA: la fuente es un fichero.
demo: $(BIN)
	@mkdir -p $(BUILD)/demo
	$(BIN) --gen rds --gen-freq 100400000 --gen-center 100000000 --gen-rate 2400000 --out $(BUILD)/demo/fm
	$(BIN) --web web --replay $(BUILD)/demo/fm.sigmf-meta --no-fpga-lab --config none --state none --decode rds@100400000 $(DEMO_ARGS)

# Carga en RAM la imagen lab validada de firmware/out.
fpga:
	@if [ -z "$(FPGA_LAB_RBF)" ]; then echo "ERROR: falta la imagen lab validada (firmware/lab_validada.txt y su .rbf en $(FPGA_OUT)/). Genérala con firmware/build_lab.sh (~20 min con Quartus)." >&2; exit 1; fi
	@[ "$$(sha256sum $(FPGA_LAB_RBF) | cut -d' ' -f1)" = "$(FPGA_LAB_SHA)" ] || { echo "ERROR: la suma de $(FPGA_LAB_RBF) no coincide con firmware/lab_validada.txt" >&2; exit 1; }
	$(call FPGA_RAM_LOAD,$(FPGA_LAB_RBF))

# Carga en RAM la imagen de serie (0.16.0) de firmware/out.
fpga-stock:
	$(call FPGA_RAM_LOAD,$(FPGA_STOCK_RBF))

# Versión de la FPGA y datos de USB (lee la placa; no escribe nada).
fpga-info:
	@command -v bladeRF-cli >/dev/null 2>&1 || { echo "ERROR: bladeRF-cli no está en el PATH." >&2; exit 1; }
	bladeRF-cli -e version
	@bladeRF-cli -e info 2>&1 | grep -iE 'fpga|usb|serial|serie|firmware|board|placa|version' || echo "(la salida de 'info' no contiene líneas de FPGA/USB)"

# Lista de objetivos principales.
help:
	@echo "Objetivos de BladeRF Lab:"
	@echo "  make                  compila $(BIN) (CUDA automático si hay nvcc)"
	@echo "  make CUDA=0           compila sin GPU"
	@echo "  make run              compila y arranca el servidor web (RUN_ARGS=\"...\" para opciones)"
	@echo "  make demo             modo demostración sin placa (emisora de FM con RDS sintética en bucle)"
	@echo "  make fpga             carga en RAM la FPGA lab validada (la flash no se toca)"
	@echo "  make fpga-stock       carga en RAM la FPGA de serie 0.16.0 (la flash no se toca)"
	@echo "  make fpga-info        muestra la versión de la FPGA y los datos USB de la placa"
	@echo "  make test             compila y ejecuta las pruebas (T=ais → solo una)"
	@echo "  make check            compilación con -Werror y todas las pruebas"
	@echo "  make SAN=1 test       pruebas con AddressSanitizer y UBSan"
	@echo "  make webtest          pruebas E2E de la interfaz web"
	@echo "  make ci               integración continua local (tests/ci.sh)"
	@echo "  make clean            borra $(BUILD)"

# Batería E2E de la interfaz web (Chromium por CDP, servidores --replay y mock; ver docs/calidad/QA_WEB.md).
# SOAK=600 alarga la prueba de fugas a 10 minutos. Usa el binario de BUILD (por defecto el de este make).
webtest: $(BIN)
	BIN=$(abspath $(BIN)) node tests/web_e2e.mjs --soak $(or $(SOAK),60) $(WEBARGS)
	@# Estrés del host (add/move/remove deprisa con DDC de GPU) contra un servidor propio en 8807.
	@mkdir -p $(BUILD)/webtest
	$(BIN) --gen rds --gen-freq 100400000 --gen-center 100000000 --gen-rate 2400000 --out $(BUILD)/webtest/fm
	$(BIN) --port 8807 --replay $(BUILD)/webtest/fm.sigmf-meta --config none --recdir $(BUILD)/webtest/rec --web web > $(BUILD)/webtest/stress_srv.log 2>&1 & echo $$! > $(BUILD)/webtest/stress.pid
	sleep 2; node tests/stress_host.mjs ws://127.0.0.1:8807/ws 100; rc=$$?; kill -9 $$(cat $(BUILD)/webtest/stress.pid) 2>/dev/null; rm -f $(BUILD)/webtest/stress.pid; exit $$rc

# Integración continua local (tests/ci.sh): cada paso compila en build/ci/<paso>.
# CI_SKIP="tsan fuzz" make ci salta pasos; tests/ci.sh fuzz ejecuta solo ese paso.
.PHONY: ci fuzz tsan realtest bench linkcheck
ci:
	tests/ci.sh

fuzz:
	tests/fuzz/run.sh

tsan:
	tests/tsan.sh

realtest:
	tests/realtest.sh

bench:
	tests/bench_decoders.sh

linkcheck:
	tests/ci.sh linkcheck

clean:
	rm -rf $(BUILD)

-include $(shell find $(BUILD)/obj -name '*.d' 2>/dev/null)
