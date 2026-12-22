#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Parameter.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Annotations {
    /** @brief The right-hand side of `type E = enum : u8 { ... }`.
     *
     * A member is a Parameter without an annotation. Its initializer is the
     * explicit tag value.
     */
    template<typename OffsetType = std::size_t>
    class EnumAnnotationNode : public BaseAnnotationNode<OffsetType> {
       private:
        Annotation<OffsetType>             m_tag_type;
        std::vector<Parameter<OffsetType>> m_members;
        bool                               m_is_abstract;

       public:
        EnumAnnotationNode(Annotation<OffsetType>             tag_type,
                           std::vector<Parameter<OffsetType>> members,
                           bool is_abstract = false) :
            m_tag_type(std::move(tag_type)), m_members(std::move(members)),
            m_is_abstract(is_abstract) {
        }

        BaseAnnotationKind get_base_kind() const override {
            return BaseAnnotationKind::Enum;
        }

        /** @brief Returns the written tag type, or nullptr. */
        Annotation<OffsetType> get_tag_type() const {
            return this->m_tag_type;
        }

        const std::vector<Parameter<OffsetType>>& get_members() const {
            return this->m_members;
        }

        /** @brief Returns whether a signature file hides the members. */
        bool is_abstract() const {
            return this->m_is_abstract;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Annotations
