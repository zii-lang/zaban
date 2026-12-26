#pragma once

#include <Z/Zaban/AST/Expressions/FunctionExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/GenericParameter.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Expressions {
    /** @brief A function expression with type parameters:
     * `func<T : Add>(a: T, b: T) : T { ... }`. */
    template<typename OffsetType = std::size_t>
    class FunctionExpressionNode
        : public AST::FunctionExpressionNode<OffsetType> {
       private:
        GenericParameters<OffsetType> m_generics;

       public:
        FunctionExpressionNode(GenericParameters<OffsetType>      generics,
                               std::vector<Parameter<OffsetType>> params,
                               Annotation<OffsetType>             return_type,
                               Statement<OffsetType>              body) :
            AST::FunctionExpressionNode<OffsetType>(
                std::move(params), std::move(return_type), std::move(body)),
            m_generics(std::move(generics)) {
        }

        /** @brief Returns the type parameters. Empty when not generic. */
        const GenericParameters<OffsetType>& get_generics() const {
            return this->m_generics;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Expressions
