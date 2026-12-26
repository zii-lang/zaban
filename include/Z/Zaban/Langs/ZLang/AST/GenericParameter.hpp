#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Node.hpp>
#include <memory>
#include <vector>

namespace Z::Zaban::AST::ZLang {
    /** @brief Represents one type parameter of a generic declaration.
     *
     * `T : Copy + Add = i32` has the name `T`, two bounds and a default.
     * Trait parameters use the same node and never have bounds or a default.
     */
    template<typename OffsetType = std::size_t>
    class GenericParameterNode : public ZLang::Node<OffsetType> {
       private:
        Atomic<OffsetType>                  m_name;
        std::vector<Annotation<OffsetType>> m_bounds;
        Annotation<OffsetType>              m_default;

       public:
        explicit GenericParameterNode(
            Atomic<OffsetType>                  name,
            std::vector<Annotation<OffsetType>> bounds       = {},
            Annotation<OffsetType>              default_type = nullptr) :
            m_name(std::move(name)), m_bounds(std::move(bounds)),
            m_default(std::move(default_type)) {
        }

        NodeKind z_node_kind() const override {
            return NodeKind::GenericParameter;
        }

        Atomic<OffsetType> get_name() const {
            return this->m_name;
        }

        /** @brief Returns the traits the argument has to satisfy. */
        const std::vector<Annotation<OffsetType>>& get_bounds() const {
            return this->m_bounds;
        }

        /** @brief Returns the default type, or nullptr. */
        Annotation<OffsetType> get_default() const {
            return this->m_default;
        }
    };

    template<typename OffsetType = std::size_t>
    using GenericParameter = std::shared_ptr<GenericParameterNode<OffsetType>>;

    template<typename OffsetType = std::size_t>
    using GenericParameters = std::vector<GenericParameter<OffsetType>>;
}  // namespace Z::Zaban::AST::ZLang
