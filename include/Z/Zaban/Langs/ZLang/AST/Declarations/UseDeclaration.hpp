#pragma once

#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Declaration.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Declarations {
    /** @brief Represents `use std::io` and `use out = std::io`. */
    template<typename OffsetType = std::size_t>
    class UseDeclarationNode : public DeclarationNode<OffsetType> {
       private:
        Atomic<OffsetType>              m_alias;
        std::vector<Atomic<OffsetType>> m_path;

       public:
        UseDeclarationNode(Atomic<OffsetType>              alias,
                           std::vector<Atomic<OffsetType>> path) :
            m_alias(std::move(alias)), m_path(std::move(path)) {
        }

        DeclarationKind kind() const override {
            return DeclarationKind::UseDecl;
        }

        /** @brief Returns the explicit name, or nullptr when the last path
         * segment is the name. */
        Atomic<OffsetType> get_alias() const {
            return this->m_alias;
        }

        /** @brief Returns the path segments. Never empty. */
        const std::vector<Atomic<OffsetType>>& get_path() const {
            return this->m_path;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Declarations
