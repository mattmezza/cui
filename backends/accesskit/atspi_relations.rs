            // SPDX-License-Identifier: MIT
            // The consumer also infers names from descendants. Export explicit relations only.
            if !node.data().labelled_by().is_empty() {
                let labels: Vec<_> = node
                    .labelled_by()
                    .filter(|label| filter(label) == FilterResult::Include)
                    .map(|label| label.id())
                    .map(&f)
                    .collect();
                if !labels.is_empty() {
                    relations.insert(RelationType::LabelledBy, labels);
                }
            }
