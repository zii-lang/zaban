#pragma once

#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Node.hpp>
#include <memory>
#include <vector>

namespace Z::Zaban::AST::ZLang::Expressions {
    /** @brief One `name: value` of a struct literal. */
    template<typename OffsetType = std::size_t>
    class FieldInitializerNode : public ZLang::Node<OffsetType> {
       private:
        Atomic<OffsetType>          m_name;
        AST::Expression<OffsetType> m_value;

       public:
        FieldInitializerNode(Atomic<OffsetType>          name,
                             AST::Expression<OffsetType> value) :
            m_name(std::move(name)), m_value(std::move(value)) {
        }

        NodeKind z_node_kind() const override {
            return NodeKind::FieldInitializer;
        }

        Atomic<OffsetType> get_name() const {
            return this->m_name;
        }

        AST::Expression<OffsetType> get_value() const {
            return this->m_value;
        }
    };

    template<typename OffsetType = std::size_t>
    using FieldInitializer = std::shared_ptr<FieldInitializerNode<OffsetType>>;

    /** @brief Builds a struct, or a vari case with fields.
     *
     * The type is an identifier, or a Path or Turbofish expression over one:
     * `point::<i32> { x: 1 }`, `Color::Red { a: 1, b: 2 }`.
     */
    template<typename OffsetType = std::size_t>
    class StructLiteralExpressionNode : public ExpressionNode<OffsetType> {
       private:
        AST::Expression<OffsetType>               m_type;
        std::vector<FieldInitializer<OffsetType>> m_fields;

       public:
        StructLiteralExpressionNode(
            AST::Expression<OffsetType>               type,
            std::vector<FieldInitializer<OffsetType>> fields) :
            m_type(std::move(type)), m_fields(std::move(fields)) {
        }

        ExpressionKind ex_expr_kind() const override {
            return ExpressionKind::StructLiteral;
        }

        AST::Expression<OffsetType> get_type() const {
            return this->m_type;
        }

        const std::vector<FieldInitializer<OffsetType>>& get_fields() const {
            return this->m_fields;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Expressions
