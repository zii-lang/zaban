#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Parameter.hpp>
#include <Z/Zaban/Langs/ZLang/AST/GenericParameter.hpp>
#include <memory>
#include <vector>

namespace Z::Zaban::AST::ZLang::Annotations {
    /** @brief A struct field. The initializer is the field's default value. */
    template<typename OffsetType = std::size_t>
    class StructFieldNode : public ParameterNode<OffsetType> {
       private:
        bool m_is_private;

       public:
        StructFieldNode(Atomic<OffsetType> name, Annotation<OffsetType> type,
                        Expression<OffsetType> default_value, bool is_private) :
            ParameterNode<OffsetType>(std::move(name), std::move(type),
                                      std::move(default_value)),
            m_is_private(is_private) {
        }

        /** @brief Returns whether only the field's module can use it. */
        bool is_private() const {
            return this->m_is_private;
        }
    };

    template<typename OffsetType = std::size_t>
    using StructField = std::shared_ptr<StructFieldNode<OffsetType>>;

    /** @brief The right-hand side of `type P = struct<T> { ... }`. */
    template<typename OffsetType = std::size_t>
    class StructAnnotationNode : public BaseAnnotationNode<OffsetType> {
       private:
        GenericParameters<OffsetType>        m_generics;
        std::vector<StructField<OffsetType>> m_fields;
        bool                                 m_is_abstract;

       public:
        StructAnnotationNode(GenericParameters<OffsetType>        generics,
                             std::vector<StructField<OffsetType>> fields,
                             bool is_abstract = false) :
            m_generics(std::move(generics)), m_fields(std::move(fields)),
            m_is_abstract(is_abstract) {
        }

        BaseAnnotationKind get_base_kind() const override {
            return BaseAnnotationKind::Struct;
        }

        const GenericParameters<OffsetType>& get_generics() const {
            return this->m_generics;
        }

        const std::vector<StructField<OffsetType>>& get_fields() const {
            return this->m_fields;
        }

        /** @brief Returns whether a signature file hides the fields. */
        bool is_abstract() const {
            return this->m_is_abstract;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Annotations
