#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expression.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Expressions {
    /** @brief Represents `base::member`, such as `Color::Blue`,
     * `io::print` or `i32::from`. */
    template<typename OffsetType = std::size_t>
    class PathExpressionNode : public ExpressionNode<OffsetType> {
       private:
        AST::Expression<OffsetType> m_base;
        Atomic<OffsetType>          m_member;

       public:
        PathExpressionNode(AST::Expression<OffsetType> base,
                           Atomic<OffsetType>          member) :
            m_base(std::move(base)), m_member(std::move(member)) {
        }

        ExpressionKind ex_expr_kind() const override {
            return ExpressionKind::Path;
        }

        AST::Expression<OffsetType> get_base() const {
            return this->m_base;
        }

        Atomic<OffsetType> get_member() const {
            return this->m_member;
        }
    };

    /** @brief Represents explicit generic arguments: `add::<i32>`. */
    template<typename OffsetType = std::size_t>
    class TurbofishExpressionNode : public ExpressionNode<OffsetType> {
       private:
        AST::Expression<OffsetType>         m_base;
        std::vector<Annotation<OffsetType>> m_arguments;

       public:
        TurbofishExpressionNode(AST::Expression<OffsetType>         base,
                                std::vector<Annotation<OffsetType>> arguments) :
            m_base(std::move(base)), m_arguments(std::move(arguments)) {
        }

        ExpressionKind ex_expr_kind() const override {
            return ExpressionKind::Turbofish;
        }

        AST::Expression<OffsetType> get_base() const {
            return this->m_base;
        }

        const std::vector<Annotation<OffsetType>>& get_arguments() const {
            return this->m_arguments;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Expressions
