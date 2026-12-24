#pragma once

// Unknown 用于不产生值的语法节点，Error 用于阻止同一个错误向父节点级联。
enum class DataType { Unknown, Int, Double, String, IntPointer, Void, Error };

inline const char *typeName(DataType type) {
    switch (type) {
        case DataType::Int:
            return "int";
        case DataType::Double:
            return "double";
        case DataType::String:
            return "string";
        case DataType::IntPointer:
            return "int*";
        case DataType::Void:
            return "void";
        case DataType::Error:
            return "error";
        default:
            return "unknown";
    }
}
