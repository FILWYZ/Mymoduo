# 1. 定义编译器和编译选项
CXX = g++
CXXFLAGS = -std=c++11 -Wall -O2 -pthread

# 2. 定义目录路径
INC_DIR = ./include
SRC_DIR = ./src
OBJ_DIR = ./obj
BIN_DIR = ./bin
EXE_DIR = ./example

# 3. 自动搜集所有的源文件 (.cc)
# 核心源码文件
SRCS = $(wildcard $(SRC_DIR)/*.cc)
# 转换为对应的目标对象文件路径 (.o)
OBJS = $(patsubst $(SRC_DIR)/%.cc, $(OBJ_DIR)/%.o, $(SRCS))

# 测试/示例的源文件与目标程序
TEST_SRC = $(EXE_DIR)/main.cc
TARGET = $(BIN_DIR)/muduo_echo_server

# 4. 终极目标：生成最终的可执行文件
all: $(TARGET)

# 链接阶段：将所有的 .o 文件和 main.cc 编译链接成可执行文件
$(TARGET): $(OBJS) $(TEST_SRC)
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) $(TEST_SRC) $(OBJS) -o $(TARGET)
	@echo "=================================================="
	@echo "🎉 编译链接成功！可执行文件已生成在: $(TARGET)"
	@echo "=================================================="

# 编译阶段：将 src/ 下的每个 .cc 文件单独编译成 obj/ 下的 .o 文件
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cc
	@mkdir -p $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) -c $< -o $@

# 5. 清理伪目标
.PHONY: clean
clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)
	@echo "🧹 清理完毕，所有临时对象文件和可执行文件已移除。"