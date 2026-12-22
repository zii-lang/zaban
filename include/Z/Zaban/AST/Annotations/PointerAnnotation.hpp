#pragma once

#include <Z/Zaban/AST/Annotation.hpp>

namespace Z::Zaban::AST::Annotations {

    /** @brief Represents a pointer type annotation.
     *
     * Wraps another annotation as the pointed-to type.
     */
    template<typename OffsetType = std::size_t>
    class PointerAnnotation : public AnnotationNode<OffsetType> {
       private:
        Annotation<OffsetType> pointee;
        // Whether the pointee is read-only through this pointer.
        bool m_is_const = false;

       public:
        explicit PointerAnnotation(Annotation<OffsetType> p,
                                   bool                   is_const = false) :
            pointee(std::move(p)), m_is_const(is_const) {
        }

        AnnotationKind get_annotation_kind() const override {
            return AnnotationKind::Pointer;
        }

        /** @brief Returns the pointed-to annotation. */
        Annotation<OffsetType> get_pointee() const {
            return pointee;
        }

        /** @brief Returns whether the pointee is read-only through this
         * pointer. */
        bool is_const() const {
            return m_is_const;
        }

        Annotation<OffsetType> as_ptr() const {
            return std::make_shared<PointerAnnotation<OffsetType>>(*this);
        }
    };
}  // namespace Z::Zaban::AST::Annotations
