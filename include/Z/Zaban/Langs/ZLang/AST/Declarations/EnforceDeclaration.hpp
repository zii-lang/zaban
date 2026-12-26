#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Declaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/GenericParameter.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Item.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Declarations {
    /** @brief Represents `enforce<T> Name<Args> for Type { items }`. */
    template<typename OffsetType = std::size_t>
    class EnforceDeclarationNode : public DeclarationNode<OffsetType> {
       private:
        GenericParameters<OffsetType>       m_generics;
        Atomic<OffsetType>                  m_trait;
        std::vector<Annotation<OffsetType>> m_arguments;
        Annotation<OffsetType>              m_target;
        std::vector<Item<OffsetType>>       m_items;

       public:
        EnforceDeclarationNode(GenericParameters<OffsetType>       generics,
                               Atomic<OffsetType>                  trait,
                               std::vector<Annotation<OffsetType>> arguments,
                               Annotation<OffsetType>              target,
                               std::vector<Item<OffsetType>>       items) :
            m_generics(std::move(generics)), m_trait(std::move(trait)),
            m_arguments(std::move(arguments)), m_target(std::move(target)),
            m_items(std::move(items)) {
        }

        DeclarationKind kind() const override {
            return DeclarationKind::EnforceDecl;
        }

        /** @brief Returns the parameters of a blanket enforce. */
        const GenericParameters<OffsetType>& get_generics() const {
            return this->m_generics;
        }

        Atomic<OffsetType> get_trait() const {
            return this->m_trait;
        }

        /** @brief Returns the trait's extra arguments, `<u8>` in
         * `enforce From<u8> for i32`. */
        const std::vector<Annotation<OffsetType>>& get_arguments() const {
            return this->m_arguments;
        }

        /** @brief Returns the type after `for`. */
        Annotation<OffsetType> get_target() const {
            return this->m_target;
        }

        const std::vector<Item<OffsetType>>& get_items() const {
            return this->m_items;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Declarations
