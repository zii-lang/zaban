#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Parameter.hpp>
#include <Z/Zaban/AST/Statement.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Node.hpp>
#include <memory>
#include <vector>

namespace Z::Zaban::AST::ZLang {
    /** @brief Base node for what a trait or an enforce block lists. */
    template<typename OffsetType = std::size_t>
    class ItemNode : public ZLang::Node<OffsetType> {
       private:
        Atomic<OffsetType> m_name;

       protected:
        explicit ItemNode(Atomic<OffsetType> name) : m_name(std::move(name)) {
        }

       public:
        Atomic<OffsetType> get_name() const {
            return this->m_name;
        }
    };

    template<typename OffsetType = std::size_t>
    using Item = std::shared_ptr<ItemNode<OffsetType>>;

    /** @brief A named function: `add: func(self: T, rhs: T) : T`.
     *
     * A trait lists it without a body, and an enforce block with one.
     */
    template<typename OffsetType = std::size_t>
    class FunctionItemNode : public ItemNode<OffsetType> {
       private:
        std::vector<Parameter<OffsetType>> m_params;
        Annotation<OffsetType>             m_return_type;
        Statement<OffsetType>              m_body;

       public:
        FunctionItemNode(Atomic<OffsetType>                 name,
                         std::vector<Parameter<OffsetType>> params,
                         Annotation<OffsetType>             return_type,
                         Statement<OffsetType>              body = nullptr) :
            ItemNode<OffsetType>(std::move(name)), m_params(std::move(params)),
            m_return_type(std::move(return_type)), m_body(std::move(body)) {
        }

        NodeKind z_node_kind() const override {
            return NodeKind::FunctionItem;
        }

        const std::vector<Parameter<OffsetType>>& get_params() const {
            return this->m_params;
        }

        /** @brief Returns the result type, or nullptr. */
        Annotation<OffsetType> get_return_type() const {
            return this->m_return_type;
        }

        /** @brief Returns the body, or nullptr for a signature. */
        Statement<OffsetType> get_body() const {
            return this->m_body;
        }
    };

    /** @brief An associated type.
     *
     * A trait declares it, `type Item : Show`, and an enforce block defines
     * it, `type Item = u32`.
     */
    template<typename OffsetType = std::size_t>
    class AssociatedTypeItemNode : public ItemNode<OffsetType> {
       private:
        std::vector<Annotation<OffsetType>> m_bounds;
        Annotation<OffsetType>              m_definition;

       public:
        AssociatedTypeItemNode(Atomic<OffsetType>                  name,
                               std::vector<Annotation<OffsetType>> bounds,
                               Annotation<OffsetType>              definition) :
            ItemNode<OffsetType>(std::move(name)), m_bounds(std::move(bounds)),
            m_definition(std::move(definition)) {
        }

        NodeKind z_node_kind() const override {
            return NodeKind::AssociatedTypeItem;
        }

        const std::vector<Annotation<OffsetType>>& get_bounds() const {
            return this->m_bounds;
        }

        /** @brief Returns the defined type, or nullptr in a trait. */
        Annotation<OffsetType> get_definition() const {
            return this->m_definition;
        }
    };
}  // namespace Z::Zaban::AST::ZLang
