#pragma once

#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Condition.hpp>
#include <Z/Zaban/AST/Expression.hpp>
#include <Z/Zaban/AST/Node.hpp>              // Node
#include <Z/Zaban/Langs/ZLang/AST/Node.hpp>  // ZLang::Node
#include <Z/Zaban/Langs/ZLang/AST/Pattern.hpp>
#include <memory>
#include <optional>
#include <vector>

namespace Z::Zaban::AST::ZLang {
    enum class FunctionConditionKind {
        /// `[] f` passes every header.
        PassAll,
        /// `[a, b] f` passes exactly the listed expressions.
        Exact,
    };

    enum class ConditionKind {
        Half,
        Expression,
        Group,
        Binary,
        Function,
        Pattern,
    };

    template<typename OffsetType>
    class ConditionNode;

    template<typename OffsetType = std::size_t>
    using Condition = std::shared_ptr<ConditionNode<OffsetType>>;

    template<typename OffsetType = std::size_t>
    class ConditionNode : public ZLang::Node<OffsetType> {
       public:
        NodeKind z_node_kind() const override {
            return NodeKind::Condition;
        }
        virtual ConditionKind get_condition_kind() const = 0;
    };

    template<typename OffsetType = std::size_t>
    class GroupConditionNode : public ConditionNode<OffsetType> {
       private:
        Condition<OffsetType> m_inner;

       public:
        GroupConditionNode(Condition<OffsetType> inner) : m_inner(inner) {};
        ConditionKind get_condition_kind() const override {
            return ConditionKind::Group;
        }

        Condition<OffsetType> get_inner() const {
            return this->m_inner;
        }
    };

    /** @brief The right side of a comparison: `== 24`. */
    template<typename OffsetType = std::size_t>
    struct ConditionComparison {
        BooleanOperator             op;
        AST::Expression<OffsetType> operand;
    };

    /** @brief Calls a function with headers or explicit arguments.
     *
     * `[] add == 24` also compares the result of the call.
     */
    template<typename OffsetType = std::size_t>
    class FunctionConditionNode : public ConditionNode<OffsetType> {
       private:
        AST::Atomic<OffsetType>                        m_id;
        std::optional<ConditionComparison<OffsetType>> m_comparison;

       protected:
        FunctionConditionNode(
            AST::Atomic<OffsetType>                        callee,
            std::optional<ConditionComparison<OffsetType>> comparison) :
            m_id(std::move(callee)), m_comparison(std::move(comparison)) {
        }

       public:
        ConditionKind get_condition_kind() const override {
            return ConditionKind::Function;
        }

        virtual FunctionConditionKind get_function_condition_kind() const = 0;

        AST::Atomic<OffsetType> get_id() const {
            return this->m_id;
        }

        const std::optional<ConditionComparison<OffsetType>>& get_comparison()
            const {
            return this->m_comparison;
        }
    };

    template<typename OffsetType = std::size_t>
    using FunctionCondition =
        std::shared_ptr<FunctionConditionNode<OffsetType>>;

    template<typename OffsetType = std::size_t>
    class PassAllConditionNode : public FunctionConditionNode<OffsetType> {
       public:
        explicit PassAllConditionNode(
            Atomic<OffsetType>                             callee,
            std::optional<ConditionComparison<OffsetType>> comparison = {}) :
            FunctionConditionNode<OffsetType>(std::move(callee),
                                              std::move(comparison)) {
        }
        FunctionConditionKind get_function_condition_kind() const override {
            return FunctionConditionKind::PassAll;
        }
    };

    template<typename OffsetType = std::size_t>
    class ExactConditionNode : public FunctionConditionNode<OffsetType> {
       private:
        std::vector<AST::Expression<OffsetType>> m_arguments;

       public:
        ExactConditionNode(
            Atomic<OffsetType>                             callee,
            std::vector<AST::Expression<OffsetType>>       arguments,
            std::optional<ConditionComparison<OffsetType>> comparison = {}) :
            FunctionConditionNode<OffsetType>(std::move(callee),
                                              std::move(comparison)),
            m_arguments(std::move(arguments)) {
        }
        FunctionConditionKind get_function_condition_kind() const override {
            return FunctionConditionKind::Exact;
        }

        const std::vector<AST::Expression<OffsetType>>& get_arguments() const {
            return this->m_arguments;
        }
    };

    template<typename OffsetType = std::size_t>
    class HalfCondition : public ConditionNode<OffsetType> {
       private:
        ConditionComparison<OffsetType> m_comparison;

       public:
        explicit HalfCondition(ConditionComparison<OffsetType> comparison) :
            m_comparison(std::move(comparison)) {};

        ConditionKind get_condition_kind() const override {
            return ConditionKind::Half;
        }

        const ConditionComparison<OffsetType>& get_comparison() const {
            return this->m_comparison;
        }
    };

    /** @brief Matches a value against a pattern: `is Some(x)`. */
    template<typename OffsetType = std::size_t>
    class PatternConditionNode : public ConditionNode<OffsetType> {
       private:
        AST::Expression<OffsetType> m_subject;
        Pattern<OffsetType>         m_pattern;

       public:
        PatternConditionNode(AST::Expression<OffsetType> subject,
                             Pattern<OffsetType>         pattern) :
            m_subject(std::move(subject)), m_pattern(std::move(pattern)) {
        }

        ConditionKind get_condition_kind() const override {
            return ConditionKind::Pattern;
        }

        /** @brief Returns the matched value. nullptr means the next unused
         * header, which this condition then consumes. */
        AST::Expression<OffsetType> get_subject() const {
            return this->m_subject;
        }

        Pattern<OffsetType> get_pattern() const {
            return this->m_pattern;
        }
    };

    enum class ConditionCombinatorOperator {
        And,
        Or,
    };

    template<typename OffsetType>
    class ExpressionConditionNode : public ConditionNode<OffsetType> {
       private:
        Expression<OffsetType> m_expression;

       public:
        explicit ExpressionConditionNode(Expression<OffsetType> expression) :
            m_expression(std::move(expression)) {
        }
        ConditionKind get_condition_kind() const override {
            return ConditionKind::Expression;
        }

        Expression<OffsetType> get_expression() const {
            return this->m_expression;
        }
    };

    template<typename OffsetType = std::size_t>
    class ConditionCombinatorNode : public ConditionNode<OffsetType> {
       private:
        Condition<OffsetType>       m_lhs;
        ConditionCombinatorOperator m_op;
        Condition<OffsetType>       m_rhs;

       public:
        ConditionCombinatorNode(Condition<OffsetType>       lhs,
                                ConditionCombinatorOperator op,
                                Condition<OffsetType>       rhs) :
            m_lhs(lhs), m_op(op), m_rhs(rhs) {};
        ConditionKind get_condition_kind() const override {
            return ConditionKind::Binary;
        }

        Condition<OffsetType> get_lhs() const {
            return this->m_lhs;
        }

        ConditionCombinatorOperator get_operator() const {
            return this->m_op;
        }

        Condition<OffsetType> get_rhs() const {
            return this->m_rhs;
        }
    };
}  // namespace Z::Zaban::AST::ZLang
