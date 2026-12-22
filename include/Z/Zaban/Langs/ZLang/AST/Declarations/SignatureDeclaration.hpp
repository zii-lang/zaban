#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Declaration.hpp>
#include <Z/Zaban/AST/Parameter.hpp>
#include <Z/Zaban/Langs/ZLang/AST/GenericParameter.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Declarations {
    /** @brief Represents a function listed in a `.zi` signature file:
     * `pub push : func<T>(q: *Queue<T>, x: T)`. */
    template<typename OffsetType = std::size_t>
    class SignatureDeclarationNode : public DeclarationNode<OffsetType> {
       private:
        Atomic<OffsetType>                 m_name;
        GenericParameters<OffsetType>      m_generics;
        std::vector<Parameter<OffsetType>> m_params;
        Annotation<OffsetType>             m_return_type;

       public:
        SignatureDeclarationNode(Atomic<OffsetType>                 name,
                                 GenericParameters<OffsetType>      generics,
                                 std::vector<Parameter<OffsetType>> params,
                                 Annotation<OffsetType> return_type) :
            m_name(std::move(name)), m_generics(std::move(generics)),
            m_params(std::move(params)), m_return_type(std::move(return_type)) {
        }

        DeclarationKind kind() const override {
            return DeclarationKind::SignatureDecl;
        }

        Atomic<OffsetType> get_name() const {
            return this->m_name;
        }

        const GenericParameters<OffsetType>& get_generics() const {
            return this->m_generics;
        }

        const std::vector<Parameter<OffsetType>>& get_params() const {
            return this->m_params;
        }

        /** @brief Returns the result type, or nullptr. */
        Annotation<OffsetType> get_return_type() const {
            return this->m_return_type;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Declarations
