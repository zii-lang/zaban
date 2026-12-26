#pragma once

#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Declaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/GenericParameter.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Item.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Declarations {
    /** @brief Represents `trait Name<T, ...> { items }`.
     *
     * The first parameter stands for the type after `for` in an enforce.
     */
    template<typename OffsetType = std::size_t>
    class TraitDeclarationNode : public DeclarationNode<OffsetType> {
       private:
        Atomic<OffsetType>            m_name;
        GenericParameters<OffsetType> m_params;
        std::vector<Item<OffsetType>> m_items;

       public:
        TraitDeclarationNode(Atomic<OffsetType>            name,
                             GenericParameters<OffsetType> params,
                             std::vector<Item<OffsetType>> items) :
            m_name(std::move(name)), m_params(std::move(params)),
            m_items(std::move(items)) {
        }

        DeclarationKind kind() const override {
            return DeclarationKind::TraitDecl;
        }

        Atomic<OffsetType> get_name() const {
            return this->m_name;
        }

        const GenericParameters<OffsetType>& get_params() const {
            return this->m_params;
        }

        /** @brief Returns the signatures and associated types in source
         * order. */
        const std::vector<Item<OffsetType>>& get_items() const {
            return this->m_items;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Declarations
