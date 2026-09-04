CXX = g++
CXXFLAGS = -std=c++11 -Wall -O2 -pthread

INC_DIR = ./include
SRC_DIR = ./src
OBJ_DIR = ./obj
BIN_DIR = ./bin
EXE_DIR = ./example
TEST_DIR = ./tests

SRCS = $(wildcard $(SRC_DIR)/*.cc)
OBJS = $(patsubst $(SRC_DIR)/%.cc, $(OBJ_DIR)/%.o, $(SRCS))

SERVER_SRC = $(EXE_DIR)/main.cc
CLIENT_SRC = $(EXE_DIR)/rpc_client.cc

SERVER_TARGET = $(BIN_DIR)/rpc_server
CLIENT_TARGET = $(BIN_DIR)/rpc_client

TEST_SRCS = $(wildcard $(TEST_DIR)/*.cc)
TEST_TARGETS = $(patsubst $(TEST_DIR)/%.cc, $(BIN_DIR)/%, $(TEST_SRCS))

.PHONY: all clean test

all: $(SERVER_TARGET) $(CLIENT_TARGET)

# 单独构建全部单测（不随 all 编译，避免拖慢常规构建）
test: $(TEST_TARGETS)

$(SERVER_TARGET): $(OBJS) $(SERVER_SRC)
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) $(SERVER_SRC) $(OBJS) -o $(SERVER_TARGET)
	@echo "Built $(SERVER_TARGET)"

$(CLIENT_TARGET): $(OBJS) $(CLIENT_SRC)
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) $(CLIENT_SRC) $(OBJS) -o $(CLIENT_TARGET)
	@echo "Built $(CLIENT_TARGET)"

# 每个单测都链接全部核心目标文件（含 EventLoop/TimerQueue/MemoryPool 等）
$(BIN_DIR)/%: $(TEST_DIR)/%.cc $(OBJS)
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) $< $(OBJS) -o $@
	@echo "Built $@"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cc
	@mkdir -p $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)
	@echo "Cleaned build outputs."
