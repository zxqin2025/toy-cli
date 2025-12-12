cmake_minimum_required(VERSION 3.16)

project(CLI_MORE_PROJECT)

set(target "main.out")

add_executable(${target} main.c)

target_compile_options(${target} PRIVATE -g3 -Wall -Werror)

# sanitize address
# target_compile_options(${target} PRIVATE -fsanitize=address)
# target_link_options(${target} PRIVATE -lasan)
