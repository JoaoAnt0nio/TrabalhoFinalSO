# ==============================================================================
# Makefile - Simulador de Sistema Operacional & CPU RISC 16-bits (Integração)
# Integra o Loader (clock-loader) com a CPU modular (RegisterBank/ULA/UC).
# ==============================================================================

# Compilador e Flags
CXX       := g++
CXXFLAGS  := -std=c++17 -Wall -Wextra -Wpedantic -O2 -I. -Isrc
LDFLAGS   :=

# Windows: -static evita carregar a libstdc++ de outro programa (ex.: Git),
# o que causa segfault.
ifeq ($(OS),Windows_NT)
    CXXFLAGS += -static
    PYTHON   ?= python
else
    PYTHON   ?= python3
endif

# Diretórios
SRC_DIR     := src
CPU_DIR     := $(SRC_DIR)/cpu
REG_DIR     := $(CPU_DIR)/registers
ULA_DIR     := $(CPU_DIR)/ula
CONTROL_DIR := $(CPU_DIR)/control
LOADER_DIR  := loader
TESTS_DIR   := src/cpu/test
BUILD_DIR   := build

# Executável principal
TARGET    := simulador

# Fontes dos módulos (excluindo main.cpp)
COMMON_SRCS := \
    $(SRC_DIR)/memory.cpp \
    $(SRC_DIR)/memory/replacement.cpp \
    $(SRC_DIR)/kernel/multicore.cpp \
    $(SRC_DIR)/scheduler/scheduler.cpp \
    $(CONTROL_DIR)/control_unit.cpp \
    $(CPU_DIR)/cpu.cpp \
    $(REG_DIR)/register_bank.cpp \
    $(ULA_DIR)/ula.cpp \
    $(LOADER_DIR)/batch_manager.cpp \
    $(LOADER_DIR)/clock_core.cpp \
    $(LOADER_DIR)/metrics.cpp \
    $(LOADER_DIR)/parser.cpp \
    $(LOADER_DIR)/ram_loader.cpp \
    $(LOADER_DIR)/reporter.cpp

# Objetos correspondentes em build/
COMMON_OBJS := $(patsubst %.cpp, $(BUILD_DIR)/%.o, $(COMMON_SRCS))
MAIN_OBJ    := $(BUILD_DIR)/main.o

# Objetos específicos para testes
TEST_ULA_BIN     := $(BUILD_DIR)/test_ula
TEST_REG_BIN     := $(BUILD_DIR)/test_registers
TEST_CPU_BIN     := $(BUILD_DIR)/test_cpu
TEST_CONTROL_BIN := $(BUILD_DIR)/test_control_unit
TEST_MEM_BIN     := $(BUILD_DIR)/test_memoria
TEST_CPU_MEM_BIN := $(BUILD_DIR)/test_cpu_memoria
TEST_SUBST_BIN   := $(BUILD_DIR)/test_substituicao
TEST_MULTI_BIN   := $(BUILD_DIR)/test_multicore
TEST_SCHED_BIN   := $(BUILD_DIR)/test_scheduler
TEST_METR_BIN    := $(BUILD_DIR)/test_metricas
EXP_SUBST_BIN    := $(BUILD_DIR)/experimento_substituicao

EXP_DIR          := log/experimentos
FIG_DIR          := docs/artigo/figuras

# substituicao FIFO/LRU
SUBST_OBJS := $(BUILD_DIR)/$(SRC_DIR)/memory.o \
              $(BUILD_DIR)/$(SRC_DIR)/memory/replacement.o \
              $(BUILD_DIR)/$(LOADER_DIR)/clock_core.o \
              $(BUILD_DIR)/$(LOADER_DIR)/metrics.o

.PHONY: all run test test_ula test_registers test_cpu test_control_unit test_memoria test_cpu_memoria test_substituicao test_multicore test_scheduler test_metricas experimento_substituicao experimentos graficos clean help

# Target padrão
all: $(TARGET)

# ------------------------------------------------------------------------------
# Regra de Ligação do Executável Principal
# ------------------------------------------------------------------------------
$(TARGET): $(MAIN_OBJ) $(COMMON_OBJS)
	@echo "==> Ligando executável: $@"
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
	@echo "==> Compilação concluída com sucesso: ./$(TARGET)"

# ------------------------------------------------------------------------------
# Regra Genérica para Objetos C++ (.cpp -> .o)
# ------------------------------------------------------------------------------
$(BUILD_DIR)/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	@echo "==> Compilando: $<"
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(COMMON_OBJS:.o=.d) $(MAIN_OBJ:.o=.d) \
         $(patsubst %.cpp,$(BUILD_DIR)/%.d,$(wildcard $(TESTS_DIR)/*.cpp tests/*.cpp))

# ------------------------------------------------------------------------------
# Execução do Simulador (lote com os jobs padrão de tests/)
# ------------------------------------------------------------------------------
run: $(TARGET)
	@echo "==> Executando $(TARGET)..."
	@./$(TARGET)

# ------------------------------------------------------------------------------
# Testes Automatizados (suítes unitárias da CPU modular)
# ------------------------------------------------------------------------------
$(TEST_ULA_BIN): $(BUILD_DIR)/$(TESTS_DIR)/test_ula.o $(BUILD_DIR)/$(ULA_DIR)/ula.o
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_REG_BIN): $(BUILD_DIR)/$(TESTS_DIR)/test_registers.o $(BUILD_DIR)/$(REG_DIR)/register_bank.o
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_CPU_BIN): $(BUILD_DIR)/$(TESTS_DIR)/test_cpu_integration.o $(COMMON_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_CONTROL_BIN): $(BUILD_DIR)/$(TESTS_DIR)/test_control_unit.o \
                      $(BUILD_DIR)/$(CONTROL_DIR)/control_unit.o \
                      $(BUILD_DIR)/$(SRC_DIR)/memory.o \
                      $(BUILD_DIR)/$(REG_DIR)/register_bank.o \
                      $(BUILD_DIR)/$(ULA_DIR)/ula.o
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_MEM_BIN): $(BUILD_DIR)/tests/teste_memoria.o $(BUILD_DIR)/$(SRC_DIR)/memory.o
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_CPU_MEM_BIN): $(BUILD_DIR)/tests/teste_cpu_memoria.o \
                      $(BUILD_DIR)/$(SRC_DIR)/memory.o \
                      $(BUILD_DIR)/$(CPU_DIR)/cpu.o \
                      $(BUILD_DIR)/$(CONTROL_DIR)/control_unit.o \
                      $(BUILD_DIR)/$(REG_DIR)/register_bank.o \
                      $(BUILD_DIR)/$(ULA_DIR)/ula.o
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_SUBST_BIN): $(BUILD_DIR)/tests/teste_substituicao.o $(SUBST_OBJS) \
                  $(BUILD_DIR)/$(LOADER_DIR)/ram_loader.o
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_MULTI_BIN): $(BUILD_DIR)/tests/teste_multicore.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_SCHED_BIN): $(BUILD_DIR)/tests/test_scheduler.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_METR_BIN): $(BUILD_DIR)/tests/teste_metricas.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(EXP_SUBST_BIN): $(BUILD_DIR)/tests/experimento_substituicao.o $(SUBST_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

test_ula: $(TEST_ULA_BIN)
	@echo ""
	@echo "--- Executando Testes da ULA ---"
	@./$(TEST_ULA_BIN)

test_registers: $(TEST_REG_BIN)
	@echo ""
	@echo "--- Executando Testes dos Registradores ---"
	@./$(TEST_REG_BIN)

test_cpu: $(TEST_CPU_BIN)
	@echo ""
	@echo "--- Executando Teste de Integração da CPU ---"
	@./$(TEST_CPU_BIN)

test_control_unit: $(TEST_CONTROL_BIN)
	@echo ""
	@echo "--- Executando Testes da Unidade de Controle ---"
	@./$(TEST_CONTROL_BIN)

test_memoria: $(TEST_MEM_BIN)
	@echo ""
	@echo "--- Executando Testes de Memoria ---"
	@./$(TEST_MEM_BIN)

test_cpu_memoria: $(TEST_CPU_MEM_BIN)
	@echo ""
	@echo "--- Executando Testes CPU + Memoria ---"
	@./$(TEST_CPU_MEM_BIN)

test_substituicao: $(TEST_SUBST_BIN)
	@echo ""
	@echo "--- Executando Testes de Substituicao (FIFO/LRU) ---"
	@./$(TEST_SUBST_BIN)

test_multicore: $(TEST_MULTI_BIN)
	@echo ""
	@echo "--- Executando Testes de Multicore ---"
	@./$(TEST_MULTI_BIN)

experimento_substituicao: $(EXP_SUBST_BIN)
	@echo ""
	@echo "--- Experimento FIFO x LRU ---"
	@./$(EXP_SUBST_BIN)

test_scheduler: $(TEST_SCHED_BIN) $(TARGET)
	@./$(TEST_SCHED_BIN)
	@sh tests/test_scheduler_cli.sh

test_metricas: $(TEST_METR_BIN)
	@echo ""
	@echo "--- Executando Testes de Metricas e Logs ---"
	@./$(TEST_METR_BIN)

# Experimentos e graficos do artigo (Integrante 5)
experimentos: $(TARGET)
	@sh tests/experimentos.sh ./$(TARGET) $(EXP_DIR)

graficos: experimentos
	@$(PYTHON) tests/graficos.py $(EXP_DIR) $(FIG_DIR)

# Executa todos os testes
test: test_registers test_ula test_control_unit test_cpu test_memoria test_cpu_memoria test_substituicao test_multicore test_scheduler test_metricas
	@echo ""
	@echo "=========================================="
	@echo "  TODOS OS TESTES PASSARAM COM SUCESSO!   "
	@echo "=========================================="

# ------------------------------------------------------------------------------
# Limpeza
# ------------------------------------------------------------------------------
clean:
	@echo "==> Limpando arquivos de build..."
	rm -rf $(BUILD_DIR) $(TARGET) output.dat log
	@echo "==> Limpeza concluída."

# ------------------------------------------------------------------------------
# Ajuda
# ------------------------------------------------------------------------------
help:
	@echo "Comandos disponíveis no Makefile:"
	@echo "  make                - Compila o simulador (loader + CPU modular)"
	@echo "  make run            - Compila e executa o lote de jobs padrão"
	@echo "  make test           - Compila e executa todas as suítes de teste"
	@echo "  make test_ula       - Executa apenas os testes unitários da ULA"
	@echo "  make test_registers - Executa apenas os testes dos Registradores"
	@echo "  make test_control_unit - Executa apenas os testes da Unidade de Controle"
	@echo "  make test_cpu       - Executa o teste de integração da CPU"
	@echo "  make test_memoria   - Executa os testes unitários de Memória"
	@echo "  make test_cpu_memoria - Executa os testes de integração CPU + Memória"
	@echo "  make test_substituicao - Executa os testes de FIFO/LRU e swap"
	@echo "  make test_multicore - Executa os testes de multicore e troca de contexto"
	@echo "  make test_scheduler - Testa os quatro escalonadores e a CLI"
	@echo "  make test_metricas  - Testa as metricas (espera, retorno, Ek, throughput) e os logs"
	@echo "  make experimento_substituicao - Gera log/substituicao.csv (FIFO x LRU)"
	@echo "  make experimentos   - Roda a bateria Single-Core x Multicore em log/experimentos/"
	@echo "  make graficos       - Roda os experimentos e gera os graficos em docs/artigo/figuras/"
	@echo "  make clean          - Remove os binários e diretório de build"
	@echo "  make help           - Exibe esta mensagem de ajuda"
