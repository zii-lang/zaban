#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Expression.hpp>
#include <Z/Zaban/AST/Parameter.hpp>
#include <Z/Zaban/Langs/ZLang/AST/GenericParameter.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Node.hpp>
#include <memory>
#include <vector>

namespace Z::Zaban::AST::ZLang::Annotations {
    enum class VariantPayloadKind {
        /// `None`
        Unit,
        /// `Some(value: T)` or `Yellow(u32)`
        Positional,
        /// `Red { a: u32, b: u32 }`
        Fields,
    };

    /** @brief One case of a vari.
     *
     * Payload entries are Parameters with an annotation. The name of a
     * positional entry is only a label, and is nullptr when none is written.
     */
    template<typename OffsetType = std::size_t>
    class VariantCaseNode : public ZLang::Node<OffsetType> {
       private:
        Atomic<OffsetType>                 m_name;
        VariantPayloadKind                 m_payload_kind;
        std::vector<Parameter<OffsetType>> m_payload;
        Expression<OffsetType>             m_tag;

       public:
        VariantCaseNode(Atomic<OffsetType>                 name,
                        VariantPayloadKind                 payload_kind,
                        std::vector<Parameter<OffsetType>> payload,
                        Expression<OffsetType>             tag) :
            m_name(std::move(name)), m_payload_kind(payload_kind),
            m_payload(std::move(payload)), m_tag(std::move(tag)) {
        }

        NodeKind z_node_kind() const override {
            return NodeKind::VariantCase;
        }

        Atomic<OffsetType> get_name() const {
            return this->m_name;
        }

        VariantPayloadKind get_payload_kind() const {
            return this->m_payload_kind;
        }

        const std::vector<Parameter<OffsetType>>& get_payload() const {
            return this->m_payload;
        }

        /** @brief Returns the explicit tag value, or nullptr. */
        Expression<OffsetType> get_tag() const {
            return this->m_tag;
        }
    };

    template<typename OffsetType = std::size_t>
    using VariantCase = std::shared_ptr<VariantCaseNode<OffsetType>>;

    /** @brief The right-hand side of `type V = vari<T> : i32 { ... }`. */
    template<typename OffsetType = std::size_t>
    class VariantAnnotationNode : public BaseAnnotationNode<OffsetType> {
       private:
        GenericParameters<OffsetType>        m_generics;
        Annotation<OffsetType>               m_tag_type;
        std::vector<VariantCase<OffsetType>> m_cases;
        bool                                 m_is_abstract;

       public:
        VariantAnnotationNode(GenericParameters<OffsetType>        generics,
                              Annotation<OffsetType>               tag_type,
                              std::vector<VariantCase<OffsetType>> cases,
                              bool is_abstract = false) :
            m_generics(std::move(generics)), m_tag_type(std::move(tag_type)),
            m_cases(std::move(cases)), m_is_abstract(is_abstract) {
        }

        BaseAnnotationKind get_base_kind() const override {
            return BaseAnnotationKind::Variant;
        }

        const GenericParameters<OffsetType>& get_generics() const {
            return this->m_generics;
        }

        /** @brief Returns the written tag type, or nullptr. */
        Annotation<OffsetType> get_tag_type() const {
            return this->m_tag_type;
        }

        const std::vector<VariantCase<OffsetType>>& get_cases() const {
            return this->m_cases;
        }

        /** @brief Returns whether a signature file hides the cases. */
        bool is_abstract() const {
            return this->m_is_abstract;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Annotations
